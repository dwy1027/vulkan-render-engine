#include "render/ibl.hpp"

#include "core/vk_check.hpp"

namespace vre {
namespace {

VkDescriptorPool make_pool(VkDevice device) {
  VkDescriptorPoolSize sz{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 8};
  VkDescriptorPoolCreateInfo ci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
  ci.maxSets = 8;
  ci.poolSizeCount = 1;
  ci.pPoolSizes = &sz;
  VkDescriptorPool pool;
  VK_CHECK(vkCreateDescriptorPool(device, &ci, nullptr, &pool));
  return pool;
}

VkDescriptorSet alloc_image_set(VkDevice device, VkDescriptorPool pool, VkDescriptorSetLayout layout,
                                VkImageView view) {
  VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
  ai.descriptorPool = pool;
  ai.descriptorSetCount = 1;
  ai.pSetLayouts = &layout;
  VkDescriptorSet set;
  VK_CHECK(vkAllocateDescriptorSets(device, &ai, &set));
  VkDescriptorImageInfo info{};
  info.imageView = view;
  info.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
  VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
  w.dstSet = set;
  w.dstBinding = 0;
  w.descriptorCount = 1;
  w.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
  w.pImageInfo = &info;
  vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
  return set;
}

void dispatch_image(VkCommandBuffer cmd, Pipeline& p, VkDescriptorSet set, uint32_t w, uint32_t h) {
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p.pipeline);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, p.layout, 0, 1, &set, 0, nullptr);
  vkCmdDispatch(cmd, (w + 7) / 8, (h + 7) / 8, 1);
}

}  // namespace

void generate_ibl(VkDeviceContext& ctx, GpuAllocator& alloc, BindlessHeap& heap, PipelineLibrary& pipes,
                  VkCommandPool pool, IblMaps& maps) {
  const uint32_t env_w = 256, env_h = 128;
  const uint32_t irr = 32;
  const uint32_t pref = 128;
  const uint32_t brdf = 128;
  VkImageUsageFlags usage = VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                            VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
  maps.env = create_image_2d(ctx, alloc, env_w, env_h, VK_FORMAT_R16G16B16A16_SFLOAT, usage, 5);
  maps.irradiance = create_image_2d(ctx, alloc, irr, irr / 2, VK_FORMAT_R16G16B16A16_SFLOAT, usage);
  maps.prefilter = create_image_2d(ctx, alloc, pref, pref / 2, VK_FORMAT_R16G16B16A16_SFLOAT, usage, 5);
  maps.brdf = create_image_2d(ctx, alloc, brdf, brdf, VK_FORMAT_R16G16B16A16_SFLOAT, usage);

  VkDescriptorPool dpool = make_pool(ctx.device);
  VkCommandBuffer cmd = begin_one_shot(ctx.device, pool);

  auto to_general = [&](GpuImage& img) {
    cmd_image_barrier(cmd, img.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                      VK_PIPELINE_STAGE_2_NONE, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_NONE,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, img.aspect, img.mip_levels, img.layers);
    img.layout = VK_IMAGE_LAYOUT_GENERAL;
  };
  to_general(maps.env);
  to_general(maps.irradiance);
  to_general(maps.prefilter);
  to_general(maps.brdf);

  // Generate env into mip 0 using a mip view.
  VkImageView env_mip0 = create_view(ctx.device, maps.env.image, maps.env.format, maps.env.aspect,
                                     VK_IMAGE_VIEW_TYPE_2D, 1, 1, 0, 0);
  VkDescriptorSet env_set = alloc_image_set(ctx.device, dpool, pipes.compute_image_layout, env_mip0);
  dispatch_image(cmd, pipes.gen_env, env_set, env_w, env_h);

  cmd_image_barrier(cmd, maps.env.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                    VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                    VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                    maps.env.aspect, maps.env.mip_levels);
  maps.env.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

  maps.env_id = heap.add_texture(ctx.device, maps.env.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

  VkDescriptorSet brdf_set = alloc_image_set(ctx.device, dpool, pipes.compute_image_layout, maps.brdf.view);
  dispatch_image(cmd, pipes.brdf_lut, brdf_set, brdf, brdf);

  // Irradiance / prefilter need bindless + storage set
  VkDescriptorSet irr_set =
      alloc_image_set(ctx.device, dpool, pipes.compute_image_layout_set1, maps.irradiance.view);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes.irradiance.pipeline);
  VkDescriptorSet sets_i[2] = {heap.set(), irr_set};
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes.irradiance.layout, 0, 2, sets_i, 0,
                          nullptr);
  vkCmdPushConstants(cmd, pipes.irradiance.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 4, &maps.env_id);
  vkCmdDispatch(cmd, (irr + 7) / 8, (irr / 2 + 7) / 8, 1);

  VkImageView pref_mip0 = create_view(ctx.device, maps.prefilter.image, maps.prefilter.format,
                                      maps.prefilter.aspect, VK_IMAGE_VIEW_TYPE_2D, 1, 1, 0, 0);
  VkDescriptorSet pref_set = alloc_image_set(ctx.device, dpool, pipes.compute_image_layout_set1, pref_mip0);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes.prefilter.pipeline);
  VkDescriptorSet sets_p[2] = {heap.set(), pref_set};
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipes.prefilter.layout, 0, 2, sets_p, 0,
                          nullptr);
  struct {
    uint32_t env_id;
    float roughness;
  } pc{maps.env_id, 0.0f};
  vkCmdPushConstants(cmd, pipes.prefilter.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 8, &pc);
  vkCmdDispatch(cmd, (pref + 7) / 8, (pref / 2 + 7) / 8, 1);

  auto to_sampled = [&](GpuImage& img) {
    cmd_image_barrier(cmd, img.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                      VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                      VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, img.aspect,
                      img.mip_levels, img.layers);
    img.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  };
  to_sampled(maps.irradiance);
  to_sampled(maps.prefilter);
  to_sampled(maps.brdf);

  end_one_shot(ctx.device, pool, ctx.graphics_queue, cmd);

  maps.irradiance_id =
      heap.add_texture(ctx.device, maps.irradiance.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  maps.prefilter_id =
      heap.add_texture(ctx.device, maps.prefilter.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  maps.brdf_id = heap.add_texture(ctx.device, maps.brdf.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

  vkDestroyImageView(ctx.device, env_mip0, nullptr);
  vkDestroyImageView(ctx.device, pref_mip0, nullptr);
  vkDestroyDescriptorPool(ctx.device, dpool, nullptr);
}

void destroy_ibl(VkDeviceContext& ctx, GpuAllocator& alloc, IblMaps& maps) {
  destroy_image(ctx, alloc, maps.env);
  destroy_image(ctx, alloc, maps.irradiance);
  destroy_image(ctx, alloc, maps.prefilter);
  destroy_image(ctx, alloc, maps.brdf);
}

}  // namespace vre
