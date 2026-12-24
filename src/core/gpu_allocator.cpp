#include "core/gpu_allocator.hpp"

#include "core/vk_check.hpp"

namespace vre {

void GpuAllocator::init(VkDeviceContext& ctx) {
  VmaVulkanFunctions fns{};
  fns.vkGetInstanceProcAddr = vkGetInstanceProcAddr;
  fns.vkGetDeviceProcAddr = vkGetDeviceProcAddr;

  VmaAllocatorCreateInfo ci{};
  ci.physicalDevice = ctx.physical;
  ci.device = ctx.device;
  ci.instance = ctx.instance;
  ci.vulkanApiVersion = VK_API_VERSION_1_3;
  ci.pVulkanFunctions = &fns;
  if (ctx.caps.buffer_device_address) {
    ci.flags |= VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
  }
  VK_CHECK(vmaCreateAllocator(&ci, &allocator_));
}

void GpuAllocator::shutdown() {
  if (allocator_) {
    vmaDestroyAllocator(allocator_);
    allocator_ = VK_NULL_HANDLE;
  }
}

VkBuffer GpuAllocator::create_buffer(VkDeviceSize size, VkBufferUsageFlags usage, VmaMemoryUsage mem,
                                     VmaAllocation& alloc, VmaAllocationInfo* info,
                                     VkMemoryPropertyFlags required) {
  VkBufferCreateInfo bci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
  bci.size = size;
  bci.usage = usage;
  bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  VmaAllocationCreateInfo aci{};
  aci.usage = mem;
  aci.requiredFlags = required;
  if (mem == VMA_MEMORY_USAGE_AUTO_PREFER_HOST || (required & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)) {
    aci.flags |= VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
  }
  VkBuffer buf = VK_NULL_HANDLE;
  VK_CHECK(vmaCreateBuffer(allocator_, &bci, &aci, &buf, &alloc, info));
  return buf;
}

void GpuAllocator::destroy_buffer(VkBuffer buf, VmaAllocation alloc) {
  if (buf) {
    vmaDestroyBuffer(allocator_, buf, alloc);
  }
}

VkImage GpuAllocator::create_image(const VkImageCreateInfo& ci, VmaMemoryUsage mem, VmaAllocation& alloc) {
  VmaAllocationCreateInfo aci{};
  aci.usage = mem;
  VkImage img = VK_NULL_HANDLE;
  VK_CHECK(vmaCreateImage(allocator_, &ci, &aci, &img, &alloc, nullptr));
  return img;
}

void GpuAllocator::destroy_image(VkImage img, VmaAllocation alloc) {
  if (img) {
    vmaDestroyImage(allocator_, img, alloc);
  }
}

void* GpuAllocator::map(VmaAllocation alloc) {
  void* p = nullptr;
  VK_CHECK(vmaMapMemory(allocator_, alloc, &p));
  return p;
}

void GpuAllocator::unmap(VmaAllocation alloc) { vmaUnmapMemory(allocator_, alloc); }

}  // namespace vre
