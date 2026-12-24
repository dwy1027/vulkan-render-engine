#pragma once

#include "core/vk_device.hpp"
#include "rhi/resources.hpp"

#include <vector>

namespace vre {

constexpr uint32_t kMaxBindlessTextures = 1024;
constexpr uint32_t kFramesInFlight = 2;

// Set 0:
//   binding 0: sampled images[]
//   binding 1: immutable sampler
//   binding 2: storage buffers[] (instances, materials, draws, visibility)
//   binding 3: acceleration structure (optional)
class BindlessHeap {
 public:
  void init(VkDeviceContext& ctx, bool with_rt);
  void shutdown(VkDevice device);

  uint32_t add_texture(VkDevice device, VkImageView view, VkImageLayout layout);
  void update_storage_buffer(VkDevice device, uint32_t slot, VkBuffer buffer, VkDeviceSize size);
  void update_tlas(VkDevice device, VkAccelerationStructureKHR tlas);

  VkDescriptorSetLayout layout() const { return layout_; }
  const VkDescriptorSet& set() const { return set_; }
  VkSampler sampler() const { return sampler_; }
  VkSampler shadow_sampler() const { return shadow_sampler_; }

 private:
  VkDescriptorSetLayout layout_ = VK_NULL_HANDLE;
  VkDescriptorPool pool_ = VK_NULL_HANDLE;
  VkDescriptorSet set_ = VK_NULL_HANDLE;
  VkSampler sampler_ = VK_NULL_HANDLE;
  VkSampler shadow_sampler_ = VK_NULL_HANDLE;
  uint32_t next_texture_ = 0;
  bool with_rt_ = false;
};

}  // namespace vre
