#pragma once

#include "core/vk_device.hpp"
#include "rhi/bindless.hpp"

#include <string>
#include <vector>

namespace vre {

struct Pipeline {
  VkPipeline pipeline = VK_NULL_HANDLE;
  VkPipelineLayout layout = VK_NULL_HANDLE;
};

struct PipelineLibrary {
  Pipeline pbr;
  Pipeline pbr_rt;
  Pipeline shadow;
  Pipeline depth_prepass;
  Pipeline sky;
  Pipeline tonemap;
  Pipeline fxaa;
  Pipeline cull;
  Pipeline hiz;
  Pipeline brdf_lut;
  Pipeline gen_env;
  Pipeline irradiance;
  Pipeline prefilter;

  VkDescriptorSetLayout compute_image_layout = VK_NULL_HANDLE;  // set 0 or 1 storage image
  VkDescriptorSetLayout compute_image_layout_set1 = VK_NULL_HANDLE;

  void init(VkDeviceContext& ctx, BindlessHeap& heap, VkFormat hdr, VkFormat ldr, VkFormat depth,
            const std::string& spv_dir);
  void shutdown(VkDevice device);
};

}  // namespace vre
