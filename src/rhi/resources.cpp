#include "rhi/resources.hpp"

#include "core/log.hpp"
#include "core/vk_check.hpp"
#include "cpu/frustum.hpp"

#include <glm/glm.hpp>

#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace vre {

GpuBuffer create_buffer(VkDeviceContext& ctx, GpuAllocator& alloc, VkDeviceSize size,
                        VkBufferUsageFlags usage, bool host_visible) {
  GpuBuffer b;
  b.size = size;
  VmaAllocationInfo info{};
  VmaMemoryUsage mem = host_visible ? VMA_MEMORY_USAGE_AUTO_PREFER_HOST : VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
  VkMemoryPropertyFlags req = host_visible ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT : 0;
  if (ctx.caps.buffer_device_address) {
    usage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;
  }
  b.buffer = alloc.create_buffer(size, usage, mem, b.alloc, &info, req);
  b.mapped = info.pMappedData;
  if (ctx.caps.buffer_device_address && (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)) {
    VkBufferDeviceAddressInfo ai{VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO};
    ai.buffer = b.buffer;
    b.address = vkGetBufferDeviceAddress(ctx.device, &ai);
  }
  return b;
}

void destroy_buffer(GpuAllocator& alloc, GpuBuffer& b) {
  alloc.destroy_buffer(b.buffer, b.alloc);
  b = {};
}

VkCommandBuffer begin_one_shot(VkDevice device, VkCommandPool pool) {
  VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
  ai.commandPool = pool;
  ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  ai.commandBufferCount = 1;
  VkCommandBuffer cmd;
  VK_CHECK(vkAllocateCommandBuffers(device, &ai, &cmd));
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  VK_CHECK(vkBeginCommandBuffer(cmd, &bi));
  return cmd;
}

void end_one_shot(VkDevice device, VkCommandPool pool, VkQueue queue, VkCommandBuffer cmd) {
  VK_CHECK(vkEndCommandBuffer(cmd));
  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  si.commandBufferCount = 1;
  si.pCommandBuffers = &cmd;
  VK_CHECK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE));
  VK_CHECK(vkQueueWaitIdle(queue));
  vkFreeCommandBuffers(device, pool, 1, &cmd);
}

void upload_buffer(VkDeviceContext& ctx, GpuAllocator& alloc, GpuBuffer& dst, const void* data,
                   VkDeviceSize size) {
  GpuBuffer staging = create_buffer(ctx, alloc, size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true);
  std::memcpy(staging.mapped, data, size_t(size));
  VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
  pci.queueFamilyIndex = ctx.graphics_family;
  pci.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
  VkCommandPool pool;
  VK_CHECK(vkCreateCommandPool(ctx.device, &pci, nullptr, &pool));
  VkCommandBuffer cmd = begin_one_shot(ctx.device, pool);
  VkBufferCopy copy{0, 0, size};
  vkCmdCopyBuffer(cmd, staging.buffer, dst.buffer, 1, &copy);
  end_one_shot(ctx.device, pool, ctx.graphics_queue, cmd);
  vkDestroyCommandPool(ctx.device, pool, nullptr);
  destroy_buffer(alloc, staging);
}

VkImageView create_view(VkDevice device, VkImage image, VkFormat format, VkImageAspectFlags aspect,
                        VkImageViewType type, uint32_t mips, uint32_t layers, uint32_t base_mip,
                        uint32_t base_layer) {
  VkImageViewCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
  ci.image = image;
  ci.viewType = type;
  ci.format = format;
  ci.subresourceRange.aspectMask = aspect;
  ci.subresourceRange.baseMipLevel = base_mip;
  ci.subresourceRange.levelCount = mips;
  ci.subresourceRange.baseArrayLayer = base_layer;
  ci.subresourceRange.layerCount = layers;
  VkImageView view;
  VK_CHECK(vkCreateImageView(device, &ci, nullptr, &view));
  return view;
}

GpuImage create_image_2d(VkDeviceContext& ctx, GpuAllocator& alloc, uint32_t w, uint32_t h,
                         VkFormat format, VkImageUsageFlags usage, uint32_t mips, uint32_t layers,
                         VkImageCreateFlags flags, VkImageViewType view_type) {
  GpuImage img;
  img.format = format;
  img.width = w;
  img.height = h;
  img.mip_levels = mips;
  img.layers = layers;
  img.aspect = (format == VK_FORMAT_D32_SFLOAT || format == VK_FORMAT_D16_UNORM)
                   ? VK_IMAGE_ASPECT_DEPTH_BIT
                   : VK_IMAGE_ASPECT_COLOR_BIT;
  VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
  ci.flags = flags;
  ci.imageType = VK_IMAGE_TYPE_2D;
  ci.format = format;
  ci.extent = {w, h, 1};
  ci.mipLevels = mips;
  ci.arrayLayers = layers;
  ci.samples = VK_SAMPLE_COUNT_1_BIT;
  ci.tiling = VK_IMAGE_TILING_OPTIMAL;
  ci.usage = usage;
  ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  img.image = alloc.create_image(ci, VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE, img.alloc);
  img.view = create_view(ctx.device, img.image, format, img.aspect, view_type, mips, layers);
  return img;
}

void destroy_image(VkDeviceContext& ctx, GpuAllocator& alloc, GpuImage& img) {
  if (img.view) {
    vkDestroyImageView(ctx.device, img.view, nullptr);
  }
  alloc.destroy_image(img.image, img.alloc);
  img = {};
}

void cmd_image_barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout old_layout,
                       VkImageLayout new_layout, VkPipelineStageFlags2 src_stage,
                       VkPipelineStageFlags2 dst_stage, VkAccessFlags2 src_access,
                       VkAccessFlags2 dst_access, VkImageAspectFlags aspect, uint32_t mips,
                       uint32_t layers, uint32_t base_mip) {
  VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
  b.srcStageMask = src_stage;
  b.srcAccessMask = src_access;
  b.dstStageMask = dst_stage;
  b.dstAccessMask = dst_access;
  b.oldLayout = old_layout;
  b.newLayout = new_layout;
  b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b.image = image;
  b.subresourceRange = {aspect, base_mip, mips, 0, layers};
  VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
  dep.imageMemoryBarrierCount = 1;
  dep.pImageMemoryBarriers = &b;
  vkCmdPipelineBarrier2(cmd, &dep);
}

VkShaderModule load_shader(VkDevice device, const std::string& path) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f) {
    throw std::runtime_error("failed to open shader: " + path);
  }
  auto size = f.tellg();
  std::vector<char> code(static_cast<size_t>(size));
  f.seekg(0);
  f.read(code.data(), size);
  VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
  ci.codeSize = code.size();
  ci.pCode = reinterpret_cast<const uint32_t*>(code.data());
  VkShaderModule mod;
  VK_CHECK(vkCreateShaderModule(device, &ci, nullptr, &mod));
  return mod;
}

}  // namespace vre
