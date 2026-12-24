#include "rhi/bindless.hpp"

#include "core/vk_check.hpp"

#include <array>

namespace vre {

void BindlessHeap::init(VkDeviceContext& ctx, bool with_rt) {
  with_rt_ = with_rt;
  VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
  sci.magFilter = VK_FILTER_LINEAR;
  sci.minFilter = VK_FILTER_LINEAR;
  sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
  sci.addressModeU = sci.addressModeV = sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  sci.maxLod = 16.0f;
  sci.anisotropyEnable = ctx.caps.sampler_anisotropy ? VK_TRUE : VK_FALSE;
  sci.maxAnisotropy = ctx.caps.sampler_anisotropy ? 8.0f : 1.0f;
  VK_CHECK(vkCreateSampler(ctx.device, &sci, nullptr, &sampler_));

  VkSamplerCreateInfo sci2 = sci;
  sci2.addressModeU = sci2.addressModeV = sci2.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
  sci2.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
  sci2.compareEnable = VK_TRUE;
  sci2.compareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
  sci2.anisotropyEnable = VK_FALSE;
  VK_CHECK(vkCreateSampler(ctx.device, &sci2, nullptr, &shadow_sampler_));

  std::vector<VkDescriptorSetLayoutBinding> bindings;
  VkDescriptorSetLayoutBinding b0{};
  b0.binding = 0;
  b0.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
  b0.descriptorCount = kMaxBindlessTextures;
  b0.stageFlags = VK_SHADER_STAGE_ALL;
  bindings.push_back(b0);

  VkDescriptorSetLayoutBinding b1{};
  b1.binding = 1;
  b1.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
  b1.descriptorCount = 1;
  b1.stageFlags = VK_SHADER_STAGE_ALL;
  b1.pImmutableSamplers = &sampler_;
  bindings.push_back(b1);

  VkDescriptorSetLayoutBinding b2{};
  b2.binding = 2;
  b2.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
  b2.descriptorCount = 16;
  b2.stageFlags = VK_SHADER_STAGE_ALL;
  bindings.push_back(b2);

  VkDescriptorSetLayoutBinding b3{};
  b3.binding = 3;
  b3.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLER;
  b3.descriptorCount = 1;
  b3.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
  b3.pImmutableSamplers = &shadow_sampler_;
  bindings.push_back(b3);

  if (with_rt) {
    VkDescriptorSetLayoutBinding b4{};
    b4.binding = 4;
    b4.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
    b4.descriptorCount = 1;
    b4.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
    bindings.push_back(b4);
  }

  std::vector<VkDescriptorBindingFlags> flags(bindings.size(),
                                              VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT |
                                                  VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT);
  if (with_rt) {
    flags.back() = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT;
  }
  // immutable samplers: still partially bound ok
  VkDescriptorSetLayoutBindingFlagsCreateInfo bf{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO};
  bf.bindingCount = uint32_t(flags.size());
  bf.pBindingFlags = flags.data();

  VkDescriptorSetLayoutCreateInfo lci{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
  lci.pNext = &bf;
  lci.flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
  lci.bindingCount = uint32_t(bindings.size());
  lci.pBindings = bindings.data();
  VK_CHECK(vkCreateDescriptorSetLayout(ctx.device, &lci, nullptr, &layout_));

  std::array<VkDescriptorPoolSize, 4> sizes{};
  sizes[0] = {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, kMaxBindlessTextures};
  sizes[1] = {VK_DESCRIPTOR_TYPE_SAMPLER, 4};
  sizes[2] = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 16};
  sizes[3] = {VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1};
  VkDescriptorPoolCreateInfo pci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
  pci.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
  pci.maxSets = 1;
  pci.poolSizeCount = with_rt ? 4 : 3;
  pci.pPoolSizes = sizes.data();
  VK_CHECK(vkCreateDescriptorPool(ctx.device, &pci, nullptr, &pool_));

  VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
  ai.descriptorPool = pool_;
  ai.descriptorSetCount = 1;
  ai.pSetLayouts = &layout_;
  VK_CHECK(vkAllocateDescriptorSets(ctx.device, &ai, &set_));
}

void BindlessHeap::shutdown(VkDevice device) {
  if (pool_) vkDestroyDescriptorPool(device, pool_, nullptr);
  if (layout_) vkDestroyDescriptorSetLayout(device, layout_, nullptr);
  if (sampler_) vkDestroySampler(device, sampler_, nullptr);
  if (shadow_sampler_) vkDestroySampler(device, shadow_sampler_, nullptr);
  pool_ = VK_NULL_HANDLE;
  layout_ = VK_NULL_HANDLE;
}

uint32_t BindlessHeap::add_texture(VkDevice device, VkImageView view, VkImageLayout layout) {
  uint32_t idx = next_texture_++;
  VkDescriptorImageInfo info{};
  info.imageView = view;
  info.imageLayout = layout;
  VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
  w.dstSet = set_;
  w.dstBinding = 0;
  w.dstArrayElement = idx;
  w.descriptorCount = 1;
  w.descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
  w.pImageInfo = &info;
  vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
  return idx;
}

void BindlessHeap::update_storage_buffer(VkDevice device, uint32_t slot, VkBuffer buffer,
                                         VkDeviceSize size) {
  VkDescriptorBufferInfo info{buffer, 0, size};
  VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
  w.dstSet = set_;
  w.dstBinding = 2;
  w.dstArrayElement = slot;
  w.descriptorCount = 1;
  w.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
  w.pBufferInfo = &info;
  vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
}

void BindlessHeap::update_tlas(VkDevice device, VkAccelerationStructureKHR tlas) {
  if (!with_rt_) return;
  VkWriteDescriptorSetAccelerationStructureKHR as{
      VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR};
  as.accelerationStructureCount = 1;
  as.pAccelerationStructures = &tlas;
  VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
  w.pNext = &as;
  w.dstSet = set_;
  w.dstBinding = 4;
  w.descriptorCount = 1;
  w.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
  vkUpdateDescriptorSets(device, 1, &w, 0, nullptr);
}

}  // namespace vre
