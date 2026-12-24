#pragma once

#include "core/gpu_allocator.hpp"
#include "graph/render_graph.hpp"
#include "render/accel.hpp"
#include "render/gpu_types.hpp"
#include "render/ibl.hpp"
#include "render/pipelines.hpp"
#include "render/timestamps.hpp"
#include "rhi/bindless.hpp"
#include "scene/camera.hpp"
#include "scene/procedural.hpp"

#include <string>
#include <vector>

struct GLFWwindow;

namespace vre {

struct RendererSettings {
  uint32_t width = 1280;
  uint32_t height = 720;
  bool headless = false;
  bool validation = false;
  bool enable_rt = false;
  bool enable_fxaa = true;
  bool enable_hiz = true;
  float exposure = 1.0f;
};

class Renderer {
 public:
  bool init(const RendererSettings& settings, GLFWwindow* window);
  void shutdown();
  void resize(uint32_t w, uint32_t h);
  void set_scene(const CpuScene& scene);
  void draw(const Camera& camera, bool ray_shadows, bool ray_reflections);
  bool save_ldr_png(const std::string& path);
  const std::vector<PassTiming>& last_timings() const { return timestamps_.timings(); }
  double last_gpu_ms() const { return timestamps_.total_ms(); }
  VkDeviceContext& context() { return ctx_; }
  uint32_t width() const { return settings_.width; }
  uint32_t height() const { return settings_.height; }
  bool rt_available() const { return ctx_.caps.ray_query; }

 private:
  void create_targets();
  void destroy_targets();
  void create_swapchain();
  void destroy_swapchain();
  void upload_scene();
  void update_frame_ubo(const Camera& camera, bool ray_shadows, bool ray_reflections);
  void build_graph(VkCommandBuffer cmd, uint32_t swap_index);
  GpuImage make_target(uint32_t w, uint32_t h, VkFormat fmt, VkImageUsageFlags usage, uint32_t mips = 1);

  RendererSettings settings_{};
  GLFWwindow* window_ = nullptr;
  VkDeviceContext ctx_{};
  GpuAllocator alloc_{};
  BindlessHeap heap_{};
  PipelineLibrary pipes_{};
  IblMaps ibl_{};
  TimestampPool timestamps_{};
  RenderGraph graph_{};
  SceneAccel accel_{};

  VkCommandPool cmd_pool_ = VK_NULL_HANDLE;
  VkCommandBuffer cmds_[kFramesInFlight]{};
  VkFence fences_[kFramesInFlight]{};
  VkSemaphore acquire_sem_[kFramesInFlight]{};
  VkSemaphore present_sem_[kFramesInFlight]{};
  uint32_t frame_index_ = 0;

  VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
  std::vector<VkImage> swap_images_;
  std::vector<VkImageView> swap_views_;
  VkFormat swap_format_ = VK_FORMAT_B8G8R8A8_UNORM;

  GpuImage shadow_;
  GpuImage depth_;
  GpuImage hdr_;
  GpuImage ldr_;
  GpuImage ldr_fxaa_;
  GpuImage hiz_;
  GpuImage white_;
  uint32_t white_id_ = 0;
  uint32_t shadow_id_ = 0;
  uint32_t hdr_id_ = 0;
  uint32_t ldr_id_ = 0;
  uint32_t hiz_id_ = 0;
  VkFormat depth_format_ = VK_FORMAT_D32_SFLOAT;

  GpuBuffer instance_buf_;
  GpuBuffer material_buf_;
  GpuBuffer frame_buf_;
  GpuBuffer draw_buf_;
  GpuBuffer mesh_buf_;
  GpuBuffer plane_buf_;
  GpuBuffer readback_;

  std::vector<Mesh> gpu_meshes_;
  CpuScene scene_;
  std::vector<GpuMeshInfo> mesh_infos_;
  uint32_t hiz_mips_ = 1;
  bool initialized_ = false;
};

}  // namespace vre
