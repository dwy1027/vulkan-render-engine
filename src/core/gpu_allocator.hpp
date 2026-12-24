#pragma once

#include "core/vk_device.hpp"

#include <vk_mem_alloc.h>

namespace vre {

class GpuAllocator {
 public:
  void init(VkDeviceContext& ctx);
  void shutdown();

  VmaAllocator handle() const { return allocator_; }

  VkBuffer create_buffer(VkDeviceSize size, VkBufferUsageFlags usage, VmaMemoryUsage mem,
                         VmaAllocation& alloc, VmaAllocationInfo* info = nullptr,
                         VkMemoryPropertyFlags required = 0);
  void destroy_buffer(VkBuffer buf, VmaAllocation alloc);

  VkImage create_image(const VkImageCreateInfo& ci, VmaMemoryUsage mem, VmaAllocation& alloc);
  void destroy_image(VkImage img, VmaAllocation alloc);

  void* map(VmaAllocation alloc);
  void unmap(VmaAllocation alloc);

 private:
  VmaAllocator allocator_ = VK_NULL_HANDLE;
};

}  // namespace vre
