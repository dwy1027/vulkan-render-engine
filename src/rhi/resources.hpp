#pragma once

#include "core/gpu_allocator.hpp"
#include "cpu/frustum.hpp"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace vre {

struct GpuBuffer {
  VkBuffer buffer = VK_NULL_HANDLE;
  VmaAllocation alloc = VK_NULL_HANDLE;
  VkDeviceSize size = 0;
  void* mapped = nullptr;
  VkDeviceAddress address = 0;
};

struct GpuImage {
  VkImage image = VK_NULL_HANDLE;
  VkImageView view = VK_NULL_HANDLE;
  VmaAllocation alloc = VK_NULL_HANDLE;
  VkFormat format = VK_FORMAT_UNDEFINED;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t mip_levels = 1;
  uint32_t layers = 1;
  VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
  VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
};

struct Vertex {
  glm::vec3 pos;
  glm::vec3 nrm;
  glm::vec2 uv;
  glm::vec4 tangent;
};

struct Mesh {
  GpuBuffer vertices;
  GpuBuffer indices;
  uint32_t index_count = 0;
  uint32_t vertex_count = 0;
  cpu::Aabb bounds;
};

GpuBuffer create_buffer(VkDeviceContext& ctx, GpuAllocator& alloc, VkDeviceSize size,
                        VkBufferUsageFlags usage, bool host_visible);
void destroy_buffer(GpuAllocator& alloc, GpuBuffer& b);
void upload_buffer(VkDeviceContext& ctx, GpuAllocator& alloc, GpuBuffer& dst, const void* data,
                   VkDeviceSize size);

GpuImage create_image_2d(VkDeviceContext& ctx, GpuAllocator& alloc, uint32_t w, uint32_t h,
                         VkFormat format, VkImageUsageFlags usage, uint32_t mips = 1,
                         uint32_t layers = 1, VkImageCreateFlags flags = 0,
                         VkImageViewType view_type = VK_IMAGE_VIEW_TYPE_2D);
void destroy_image(VkDeviceContext& ctx, GpuAllocator& alloc, GpuImage& img);

VkImageView create_view(VkDevice device, VkImage image, VkFormat format, VkImageAspectFlags aspect,
                        VkImageViewType type, uint32_t mips, uint32_t layers, uint32_t base_mip = 0,
                        uint32_t base_layer = 0);

void cmd_image_barrier(VkCommandBuffer cmd, VkImage image, VkImageLayout old_layout,
                       VkImageLayout new_layout, VkPipelineStageFlags2 src_stage,
                       VkPipelineStageFlags2 dst_stage, VkAccessFlags2 src_access,
                       VkAccessFlags2 dst_access, VkImageAspectFlags aspect, uint32_t mips = 1,
                       uint32_t layers = 1, uint32_t base_mip = 0);

VkCommandBuffer begin_one_shot(VkDevice device, VkCommandPool pool);
void end_one_shot(VkDevice device, VkCommandPool pool, VkQueue queue, VkCommandBuffer cmd);

VkShaderModule load_shader(VkDevice device, const std::string& path);

}  // namespace vre
