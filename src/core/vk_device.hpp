#pragma once

#include <volk.h>

#include <cstdint>
#include <string>
#include <vector>

struct GLFWwindow;

namespace vre {

struct DeviceCaps {
  bool dynamic_rendering = false;
  bool synchronization2 = false;
  bool descriptor_indexing = false;
  bool draw_indirect_count = false;
  bool multi_draw_indirect = false;
  bool ray_query = false;
  bool acceleration_structure = false;
  bool buffer_device_address = false;
  bool sampler_anisotropy = false;
  bool fill_mode_non_solid = false;
  bool timeline_semaphore = false;
  bool host_query_reset = false;
  float timestamp_period = 1.0f;
  uint32_t max_sampled_images = 0;
  std::string device_name;
  std::string driver_name;
  uint32_t api_version = 0;
  VkPhysicalDeviceType device_type = VK_PHYSICAL_DEVICE_TYPE_OTHER;
};

struct VkDeviceContext {
  VkInstance instance = VK_NULL_HANDLE;
  VkDebugUtilsMessengerEXT debug = VK_NULL_HANDLE;
  VkPhysicalDevice physical = VK_NULL_HANDLE;
  VkDevice device = VK_NULL_HANDLE;
  VkQueue graphics_queue = VK_NULL_HANDLE;
  VkQueue present_queue = VK_NULL_HANDLE;
  uint32_t graphics_family = 0;
  uint32_t present_family = 0;
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  DeviceCaps caps;
  bool validation_enabled = false;
  int validation_errors = 0;
  int validation_warnings = 0;

  void create_instance(bool enable_validation, bool headless, GLFWwindow* window);
  void create_surface(GLFWwindow* window);
  void pick_device(bool prefer_discrete);
  void create_device(bool enable_ray_query);
  void destroy();

  uint32_t find_memory_type(uint32_t bits, VkMemoryPropertyFlags flags) const;
  VkFormat find_depth_format() const;
  VkSampleCountFlagBits max_usable_sample_count() const { return VK_SAMPLE_COUNT_1_BIT; }
};

}  // namespace vre
