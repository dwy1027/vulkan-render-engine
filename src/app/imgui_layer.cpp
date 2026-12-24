#include "app/imgui_layer.hpp"

#include "core/vk_check.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_vulkan.h>

namespace vre {

void ImGuiLayer::init(VkDeviceContext& ctx, GLFWwindow* window, VkFormat swap_format) {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::StyleColorsDark();
  ImGui_ImplGlfw_InitForVulkan(window, true);

  VkDescriptorPoolSize sz{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 16};
  VkDescriptorPoolCreateInfo pci{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
  pci.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
  pci.maxSets = 16;
  pci.poolSizeCount = 1;
  pci.pPoolSizes = &sz;
  VK_CHECK(vkCreateDescriptorPool(ctx.device, &pci, nullptr, &pool_));

  ImGui_ImplVulkan_InitInfo info{};
  info.Instance = ctx.instance;
  info.PhysicalDevice = ctx.physical;
  info.Device = ctx.device;
  info.QueueFamily = ctx.graphics_family;
  info.Queue = ctx.graphics_queue;
  info.DescriptorPool = pool_;
  info.MinImageCount = 2;
  info.ImageCount = 2;
  info.MSAASamples = VK_SAMPLE_COUNT_1_BIT;
  info.UseDynamicRendering = true;
  info.PipelineRenderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
  info.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
  info.PipelineRenderingCreateInfo.pColorAttachmentFormats = &swap_format;
  ImGui_ImplVulkan_Init(&info);
  ready_ = true;
}

void ImGuiLayer::shutdown(VkDevice device) {
  if (!ready_) return;
  ImGui_ImplVulkan_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
  if (pool_) vkDestroyDescriptorPool(device, pool_, nullptr);
  ready_ = false;
}

void ImGuiLayer::begin() {
  ImGui_ImplVulkan_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();
}

void ImGuiLayer::draw_debug(const std::vector<PassTiming>& timings, double gpu_ms, const char* device,
                            bool rt_available, bool& ray_shadows, bool& ray_reflections, float& exposure) {
  ImGui::Begin("Renderer");
  ImGui::Text("Device: %s", device);
  ImGui::Text("GPU frame: %.3f ms", gpu_ms);
  ImGui::SliderFloat("Exposure", &exposure, 0.1f, 4.0f);
  if (rt_available) {
    ImGui::Checkbox("Ray query shadows", &ray_shadows);
    ImGui::Checkbox("Ray query reflections", &ray_reflections);
  } else {
    ImGui::TextUnformatted("Ray query: unavailable");
  }
  ImGui::Separator();
  for (const auto& t : timings) {
    ImGui::Text("%s: %.3f ms", t.name.c_str(), t.ms);
  }
  ImGui::End();
  ImGui::Render();
}

void ImGuiLayer::render(VkCommandBuffer cmd, VkImageView target, uint32_t w, uint32_t h) {
  VkRenderingAttachmentInfo color{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
  color.imageView = target;
  color.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  color.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
  color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
  ri.renderArea = {{0, 0}, {w, h}};
  ri.layerCount = 1;
  ri.colorAttachmentCount = 1;
  ri.pColorAttachments = &color;
  vkCmdBeginRendering(cmd, &ri);
  ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);
  vkCmdEndRendering(cmd);
}

}  // namespace vre
