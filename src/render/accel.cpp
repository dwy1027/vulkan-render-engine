#include "render/accel.hpp"

#include "core/log.hpp"
#include "core/vk_check.hpp"
#include "render/gpu_types.hpp"

#include <cstring>

namespace vre {
namespace {

VkDeviceAddress buffer_address(VkDevice device, VkBuffer buf) {
  VkBufferDeviceAddressInfo i{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO};
  i.buffer = buf;
  return vkGetBufferDeviceAddress(device, &i);
}

}  // namespace

bool build_scene_accel(VkDeviceContext& ctx, GpuAllocator& alloc, VkCommandPool pool,
                       const std::vector<Mesh>& meshes, const std::vector<GpuInstance>& instances,
                       SceneAccel& out) {
  if (!ctx.caps.ray_query || !vkCreateAccelerationStructureKHR) {
    return false;
  }
  out.meshes.resize(meshes.size());
  VkCommandBuffer cmd = begin_one_shot(ctx.device, pool);

  std::vector<VkAccelerationStructureInstanceKHR> tlas_instances;
  tlas_instances.reserve(instances.size());

  for (size_t mi = 0; mi < meshes.size(); ++mi) {
    const Mesh& mesh = meshes[mi];
    VkAccelerationStructureGeometryKHR geom{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
    geom.geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
    geom.flags = VK_GEOMETRY_OPAQUE_BIT_KHR;
    geom.geometry.triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
    geom.geometry.triangles.vertexFormat = VK_FORMAT_R32G32B32_SFLOAT;
    geom.geometry.triangles.vertexData.deviceAddress = buffer_address(ctx.device, mesh.vertices.buffer);
    geom.geometry.triangles.vertexStride = sizeof(Vertex);
    geom.geometry.triangles.maxVertex = mesh.vertex_count - 1;
    geom.geometry.triangles.indexType = VK_INDEX_TYPE_UINT32;
    geom.geometry.triangles.indexData.deviceAddress = buffer_address(ctx.device, mesh.indices.buffer);

    VkAccelerationStructureBuildGeometryInfoKHR build{
        VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
    build.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
    build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
    build.geometryCount = 1;
    build.pGeometries = &geom;

    uint32_t prim_count = mesh.index_count / 3;
    VkAccelerationStructureBuildSizesInfoKHR sizes{
        VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    vkGetAccelerationStructureBuildSizesKHR(ctx.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
                                            &build, &prim_count, &sizes);

    out.meshes[mi].blas_buffer =
        create_buffer(ctx, alloc, sizes.accelerationStructureSize,
                      VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
                          VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                      false);
    VkAccelerationStructureCreateInfoKHR aci{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
    aci.buffer = out.meshes[mi].blas_buffer.buffer;
    aci.size = sizes.accelerationStructureSize;
    aci.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
    VK_CHECK(vkCreateAccelerationStructureKHR(ctx.device, &aci, nullptr, &out.meshes[mi].blas));

    GpuBuffer scratch = create_buffer(ctx, alloc, sizes.buildScratchSize,
                                      VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                          VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                                      false);
    build.dstAccelerationStructure = out.meshes[mi].blas;
    build.scratchData.deviceAddress = buffer_address(ctx.device, scratch.buffer);
    VkAccelerationStructureBuildRangeInfoKHR range{};
    range.primitiveCount = prim_count;
    const VkAccelerationStructureBuildRangeInfoKHR* ranges = &range;
    vkCmdBuildAccelerationStructuresKHR(cmd, 1, &build, &ranges);

    VkMemoryBarrier2 mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
    mb.srcStageMask = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
    mb.srcAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
    mb.dstStageMask = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
    mb.dstAccessMask = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR;
    VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
    dep.memoryBarrierCount = 1;
    dep.pMemoryBarriers = &mb;
    vkCmdPipelineBarrier2(cmd, &dep);

    // scratch destroyed after submit; keep until end_one_shot by leaking into a list
    // We'll destroy after submit via storing... simpler: wait later. For now, allocate and
    // destroy after queue idle in end_one_shot - but we need the handle. Store temporarily.
    // To keep this function short, submit per mesh.
    end_one_shot(ctx.device, pool, ctx.graphics_queue, cmd);
    destroy_buffer(alloc, scratch);
    cmd = begin_one_shot(ctx.device, pool);

    VkAccelerationStructureDeviceAddressInfoKHR dai{
        VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR};
    dai.accelerationStructure = out.meshes[mi].blas;
    VkDeviceAddress blas_addr = vkGetAccelerationStructureDeviceAddressKHR(ctx.device, &dai);

    for (uint32_t ii = 0; ii < instances.size(); ++ii) {
      if (instances[ii].mesh != mi) continue;
      VkAccelerationStructureInstanceKHR inst{};
      const glm::mat4& m = instances[ii].model;
      // VkTransformMatrixKHR is 3x4 row-major
      for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 4; ++c) {
          inst.transform.matrix[r][c] = m[c][r];
        }
      }
      inst.instanceCustomIndex = ii;
      inst.mask = 0xFF;
      inst.instanceShaderBindingTableRecordOffset = 0;
      inst.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
      inst.accelerationStructureReference = blas_addr;
      tlas_instances.push_back(inst);
    }
  }

  if (tlas_instances.empty()) {
    end_one_shot(ctx.device, pool, ctx.graphics_queue, cmd);
    return false;
  }

  out.instance_buffer = create_buffer(
      ctx, alloc, tlas_instances.size() * sizeof(VkAccelerationStructureInstanceKHR),
      VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
          VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
      true);
  std::memcpy(out.instance_buffer.mapped, tlas_instances.data(),
              tlas_instances.size() * sizeof(VkAccelerationStructureInstanceKHR));

  VkAccelerationStructureGeometryKHR tgeom{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR};
  tgeom.geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
  tgeom.geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
  tgeom.geometry.instances.arrayOfPointers = VK_FALSE;
  tgeom.geometry.instances.data.deviceAddress = buffer_address(ctx.device, out.instance_buffer.buffer);

  VkAccelerationStructureBuildGeometryInfoKHR tbuild{
      VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR};
  tbuild.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  tbuild.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
  tbuild.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
  tbuild.geometryCount = 1;
  tbuild.pGeometries = &tgeom;
  uint32_t inst_count = uint32_t(tlas_instances.size());
  VkAccelerationStructureBuildSizesInfoKHR tsizes{
      VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
  vkGetAccelerationStructureBuildSizesKHR(ctx.device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
                                          &tbuild, &inst_count, &tsizes);
  out.tlas_buffer = create_buffer(ctx, alloc, tsizes.accelerationStructureSize,
                                  VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR |
                                      VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                                  false);
  VkAccelerationStructureCreateInfoKHR tci{VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR};
  tci.buffer = out.tlas_buffer.buffer;
  tci.size = tsizes.accelerationStructureSize;
  tci.type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
  VK_CHECK(vkCreateAccelerationStructureKHR(ctx.device, &tci, nullptr, &out.tlas));
  GpuBuffer scratch = create_buffer(ctx, alloc, tsizes.buildScratchSize,
                                    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                        VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
                                    false);
  tbuild.dstAccelerationStructure = out.tlas;
  tbuild.scratchData.deviceAddress = buffer_address(ctx.device, scratch.buffer);
  VkAccelerationStructureBuildRangeInfoKHR trange{};
  trange.primitiveCount = inst_count;
  const VkAccelerationStructureBuildRangeInfoKHR* trangep = &trange;
  vkCmdBuildAccelerationStructuresKHR(cmd, 1, &tbuild, &trangep);
  end_one_shot(ctx.device, pool, ctx.graphics_queue, cmd);
  destroy_buffer(alloc, scratch);
  log_info("built TLAS with %u instances", inst_count);
  return true;
}

void destroy_scene_accel(VkDeviceContext& ctx, GpuAllocator& alloc, SceneAccel& accel) {
  if (accel.tlas) vkDestroyAccelerationStructureKHR(ctx.device, accel.tlas, nullptr);
  destroy_buffer(alloc, accel.tlas_buffer);
  destroy_buffer(alloc, accel.instance_buffer);
  for (auto& m : accel.meshes) {
    if (m.blas) vkDestroyAccelerationStructureKHR(ctx.device, m.blas, nullptr);
    destroy_buffer(alloc, m.blas_buffer);
  }
  accel = {};
}

}  // namespace vre
