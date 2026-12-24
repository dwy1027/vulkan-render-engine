#pragma once

#include "core/gpu_allocator.hpp"
#include "render/gpu_types.hpp"
#include "rhi/resources.hpp"

#include <vector>

namespace vre {

struct AccelMesh {
  GpuBuffer blas_buffer;
  VkAccelerationStructureKHR blas = VK_NULL_HANDLE;
};

struct SceneAccel {
  std::vector<AccelMesh> meshes;
  GpuBuffer tlas_buffer;
  GpuBuffer instance_buffer;
  VkAccelerationStructureKHR tlas = VK_NULL_HANDLE;
};

bool build_scene_accel(VkDeviceContext& ctx, GpuAllocator& alloc, VkCommandPool pool,
                       const std::vector<Mesh>& meshes, const std::vector<GpuInstance>& instances,
                       SceneAccel& out);
void destroy_scene_accel(VkDeviceContext& ctx, GpuAllocator& alloc, SceneAccel& accel);

}  // namespace vre
