#pragma once

#include "core/vk_device.hpp"
#include "render/timestamps.hpp"

#include <vector>

struct GLFWwindow;

namespace vre {

class ImGuiLayer {
 public:
  void init(VkDeviceContext& ctx, GLFWwindow* window, VkFormat swap_format);
  void shutdown(VkDevice device);
  void begin();
  void draw_debug(const std::vector<PassTiming>& timings, double gpu_ms, const char* device,
                  bool rt_available, bool& ray_shadows, bool& ray_reflections, float& exposure);
  void render(VkCommandBuffer cmd, VkImageView target, uint32_t w, uint32_t h);

 private:
  VkDescriptorPool pool_ = VK_NULL_HANDLE;
  bool ready_ = false;
};

}  // namespace vre
