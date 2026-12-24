#include "render/renderer.hpp"

#include "core/log.hpp"
#include "core/vk_check.hpp"
#include "cpu/csm.hpp"
#include "cpu/frustum.hpp"
#include "cpu/image.hpp"

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace vre {
namespace {

void set_viewport(VkCommandBuffer cmd, uint32_t w, uint32_t h) {
  VkViewport vp{0, 0, float(w), float(h), 0, 1};
  VkRect2D sc{{0, 0}, {w, h}};
  vkCmdSetViewport(cmd, 0, 1, &vp);
  vkCmdSetScissor(cmd, 0, 1, &sc);
}

VkRenderingAttachmentInfo color_att(VkImageView view, VkAttachmentLoadOp load, VkClearValue clear) {
  VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
  a.imageView = view;
  a.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  a.loadOp = load;
  a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  a.clearValue = clear;
  return a;
}

VkRenderingAttachmentInfo depth_att(VkImageView view, VkAttachmentLoadOp load) {
  VkRenderingAttachmentInfo a{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
  a.imageView = view;
  a.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
  a.loadOp = load;
  a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  a.clearValue.depthStencil = {1.0f, 0};
  return a;
}

}  // namespace

GpuImage Renderer::make_target(uint32_t w, uint32_t h, VkFormat fmt, VkImageUsageFlags usage,
                               uint32_t mips) {
  return create_image_2d(ctx_, alloc_, w, h, fmt, usage, mips);
}

bool Renderer::init(const RendererSettings& settings, GLFWwindow* window) {
  settings_ = settings;
  window_ = window;
  ctx_.create_instance(settings.validation, settings.headless, window);
  if (!settings.headless && window) {
    ctx_.create_surface(window);
  }
  ctx_.pick_device(true);
  ctx_.create_device(settings.enable_rt);
  alloc_.init(ctx_);
  heap_.init(ctx_, ctx_.caps.ray_query);
  depth_format_ = ctx_.find_depth_format();

  VkCommandPoolCreateInfo pci{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
  pci.queueFamilyIndex = ctx_.graphics_family;
  pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  VK_CHECK(vkCreateCommandPool(ctx_.device, &pci, nullptr, &cmd_pool_));
  VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
  cai.commandPool = cmd_pool_;
  cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  cai.commandBufferCount = kFramesInFlight;
  VK_CHECK(vkAllocateCommandBuffers(ctx_.device, &cai, cmds_));
  for (uint32_t i = 0; i < kFramesInFlight; ++i) {
    VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    VK_CHECK(vkCreateFence(ctx_.device, &fi, nullptr, &fences_[i]));
    VkSemaphoreCreateInfo si{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VK_CHECK(vkCreateSemaphore(ctx_.device, &si, nullptr, &acquire_sem_[i]));
    VK_CHECK(vkCreateSemaphore(ctx_.device, &si, nullptr, &present_sem_[i]));
  }

  if (!settings.headless) {
    create_swapchain();
  }
  create_targets();

  std::string spv = VRE_SHADER_DIR;
  pipes_.init(ctx_, heap_, VK_FORMAT_R16G16B16A16_SFLOAT,
              settings.headless ? VK_FORMAT_R8G8B8A8_UNORM : swap_format_, depth_format_, spv);

  generate_ibl(ctx_, alloc_, heap_, pipes_, cmd_pool_, ibl_);

  // 1x1 white texture
  white_ = create_image_2d(ctx_, alloc_, 1, 1, VK_FORMAT_R8G8B8A8_UNORM,
                           VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
  GpuBuffer staging = create_buffer(ctx_, alloc_, 4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true);
  uint8_t px[4] = {255, 255, 255, 255};
  std::memcpy(staging.mapped, px, 4);
  VkCommandBuffer cmd = begin_one_shot(ctx_.device, cmd_pool_);
  cmd_image_barrier(cmd, white_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                    VK_PIPELINE_STAGE_2_NONE, VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_NONE,
                    VK_ACCESS_2_TRANSFER_WRITE_BIT, white_.aspect);
  VkBufferImageCopy copy{};
  copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
  copy.imageExtent = {1, 1, 1};
  vkCmdCopyBufferToImage(cmd, staging.buffer, white_.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
  cmd_image_barrier(cmd, white_.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                    VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                    VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, white_.aspect);
  end_one_shot(ctx_.device, cmd_pool_, ctx_.graphics_queue, cmd);
  destroy_buffer(alloc_, staging);
  white_.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  white_id_ = heap_.add_texture(ctx_.device, white_.view, white_.layout);

  timestamps_.init(ctx_, 16);
  initialized_ = true;
  return true;
}

void Renderer::create_swapchain() {
  VkSurfaceCapabilitiesKHR caps{};
  vkGetPhysicalDeviceSurfaceCapabilitiesKHR(ctx_.physical, ctx_.surface, &caps);
  uint32_t fcount = 0;
  vkGetPhysicalDeviceSurfaceFormatsKHR(ctx_.physical, ctx_.surface, &fcount, nullptr);
  std::vector<VkSurfaceFormatKHR> formats(fcount);
  vkGetPhysicalDeviceSurfaceFormatsKHR(ctx_.physical, ctx_.surface, &fcount, formats.data());
  swap_format_ = formats[0].format;
  VkColorSpaceKHR cs = formats[0].colorSpace;
  for (auto& f : formats) {
    if (f.format == VK_FORMAT_B8G8R8A8_UNORM) {
      swap_format_ = f.format;
      cs = f.colorSpace;
    }
  }
  VkExtent2D extent = caps.currentExtent;
  if (extent.width == UINT32_MAX) {
    extent = {settings_.width, settings_.height};
  }
  settings_.width = extent.width;
  settings_.height = extent.height;
  uint32_t img_count = std::max(caps.minImageCount + 1, 2u);
  if (caps.maxImageCount && img_count > caps.maxImageCount) img_count = caps.maxImageCount;

  VkSwapchainCreateInfoKHR ci{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
  ci.surface = ctx_.surface;
  ci.minImageCount = img_count;
  ci.imageFormat = swap_format_;
  ci.imageColorSpace = cs;
  ci.imageExtent = extent;
  ci.imageArrayLayers = 1;
  ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
  ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  ci.preTransform = caps.currentTransform;
  ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
  ci.clipped = VK_TRUE;
  VK_CHECK(vkCreateSwapchainKHR(ctx_.device, &ci, nullptr, &swapchain_));
  uint32_t n = 0;
  vkGetSwapchainImagesKHR(ctx_.device, swapchain_, &n, nullptr);
  swap_images_.resize(n);
  vkGetSwapchainImagesKHR(ctx_.device, swapchain_, &n, swap_images_.data());
  swap_views_.resize(n);
  for (uint32_t i = 0; i < n; ++i) {
    swap_views_[i] = create_view(ctx_.device, swap_images_[i], swap_format_, VK_IMAGE_ASPECT_COLOR_BIT,
                                 VK_IMAGE_VIEW_TYPE_2D, 1, 1);
  }
}

void Renderer::destroy_swapchain() {
  for (auto v : swap_views_) vkDestroyImageView(ctx_.device, v, nullptr);
  swap_views_.clear();
  swap_images_.clear();
  if (swapchain_) vkDestroySwapchainKHR(ctx_.device, swapchain_, nullptr);
  swapchain_ = VK_NULL_HANDLE;
}

void Renderer::create_targets() {
  uint32_t atlas = kShadowMapSize * 2;
  shadow_ = make_target(atlas, atlas, depth_format_,
                        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
  depth_ = make_target(settings_.width, settings_.height, depth_format_,
                       VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
  hdr_ = make_target(settings_.width, settings_.height, VK_FORMAT_R16G16B16A16_SFLOAT,
                     VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT);
  ldr_ = make_target(settings_.width, settings_.height, VK_FORMAT_R8G8B8A8_UNORM,
                     VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                         VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
  ldr_fxaa_ = make_target(settings_.width, settings_.height, VK_FORMAT_R8G8B8A8_UNORM,
                          VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
                              VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
  hiz_mips_ = 1;
  uint32_t hw = settings_.width, hh = settings_.height;
  while (hw > 1 || hh > 1) {
    hw = std::max(1u, hw / 2);
    hh = std::max(1u, hh / 2);
    ++hiz_mips_;
  }
  hiz_ = make_target(settings_.width, settings_.height, VK_FORMAT_R32_SFLOAT,
                     VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT |
                         VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                     hiz_mips_);

  shadow_id_ = heap_.add_texture(ctx_.device, shadow_.view, VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL);
  hdr_id_ = heap_.add_texture(ctx_.device, hdr_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  ldr_id_ = heap_.add_texture(ctx_.device, ldr_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
  hiz_id_ = heap_.add_texture(ctx_.device, hiz_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

  VkDeviceSize rb = VkDeviceSize(settings_.width) * settings_.height * 4;
  readback_ = create_buffer(ctx_, alloc_, rb, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true);
}

void Renderer::destroy_targets() {
  destroy_image(ctx_, alloc_, shadow_);
  destroy_image(ctx_, alloc_, depth_);
  destroy_image(ctx_, alloc_, hdr_);
  destroy_image(ctx_, alloc_, ldr_);
  destroy_image(ctx_, alloc_, ldr_fxaa_);
  destroy_image(ctx_, alloc_, hiz_);
  destroy_buffer(alloc_, readback_);
}

void Renderer::set_scene(const CpuScene& scene) {
  scene_ = scene;
  upload_scene();
}

void Renderer::upload_scene() {
  for (auto& m : gpu_meshes_) {
    destroy_buffer(alloc_, m.vertices);
    destroy_buffer(alloc_, m.indices);
  }
  gpu_meshes_.clear();
  mesh_infos_.clear();

  std::vector<Vertex> all_v;
  std::vector<uint32_t> all_i;
  for (size_t i = 0; i < scene_.mesh_vertices.size(); ++i) {
    GpuMeshInfo info;
    info.vertex_offset = int32_t(all_v.size());
    info.first_index = uint32_t(all_i.size());
    info.index_count = uint32_t(scene_.mesh_indices[i].size());
    mesh_infos_.push_back(info);
    all_v.insert(all_v.end(), scene_.mesh_vertices[i].begin(), scene_.mesh_vertices[i].end());
    all_i.insert(all_i.end(), scene_.mesh_indices[i].begin(), scene_.mesh_indices[i].end());

    Mesh gm;
    gm.vertex_count = uint32_t(scene_.mesh_vertices[i].size());
    gm.index_count = info.index_count;
    gm.bounds = scene_.mesh_bounds[i];
    gm.vertices = create_buffer(ctx_, alloc_, scene_.mesh_vertices[i].size() * sizeof(Vertex),
                                VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                                    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
                                    VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                false);
    gm.indices = create_buffer(ctx_, alloc_, scene_.mesh_indices[i].size() * sizeof(uint32_t),
                               VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                                   VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR |
                                   VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                               false);
    upload_buffer(ctx_, alloc_, gm.vertices, scene_.mesh_vertices[i].data(), gm.vertices.size);
    upload_buffer(ctx_, alloc_, gm.indices, scene_.mesh_indices[i].data(), gm.indices.size);
    gpu_meshes_.push_back(gm);
  }

  // Combined buffers stored as mesh 0 extra? Keep combined on gpu_meshes_? We'll keep a combined pair
  // in instance-independent buffers: reuse mesh_buf_? Use dedicated by appending to first mesh? 
  // Store combined in gpu_meshes_ is messy. Use instance_buf_ later. We'll keep combined as extra Mesh
  // at the end with a sentinel. Simpler: replace gpu_meshes_ drawing with combined stored in white? 
  // I'll stash combined buffers in gpu_meshes_[0] copies... Let's keep combined as members via
  // reallocating gpu_meshes_ only for BLAS and adding combined as last.
  Mesh combined;
  combined.vertex_count = uint32_t(all_v.size());
  combined.index_count = uint32_t(all_i.size());
  combined.vertices = create_buffer(ctx_, alloc_, all_v.size() * sizeof(Vertex),
                                    VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                    false);
  combined.indices = create_buffer(ctx_, alloc_, all_i.size() * sizeof(uint32_t),
                                   VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                   false);
  upload_buffer(ctx_, alloc_, combined.vertices, all_v.data(), combined.vertices.size);
  upload_buffer(ctx_, alloc_, combined.indices, all_i.data(), combined.indices.size);
  gpu_meshes_.push_back(combined);

  auto ensure = [&](GpuBuffer& b, VkDeviceSize size, VkBufferUsageFlags usage) {
    if (b.buffer) destroy_buffer(alloc_, b);
    b = create_buffer(ctx_, alloc_, size, usage, true);
  };
  ensure(instance_buf_, std::max<VkDeviceSize>(sizeof(GpuInstance), scene_.instances.size() * sizeof(GpuInstance)),
         VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
  ensure(material_buf_, std::max<VkDeviceSize>(sizeof(GpuMaterial), scene_.materials.size() * sizeof(GpuMaterial)),
         VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
  ensure(frame_buf_, sizeof(GpuFrame), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
  ensure(draw_buf_, 16 + kMaxInstances * sizeof(DrawIndexedIndirect),
         VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
  ensure(mesh_buf_, std::max<VkDeviceSize>(sizeof(GpuMeshInfo), mesh_infos_.size() * sizeof(GpuMeshInfo)),
         VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
  ensure(plane_buf_, sizeof(glm::vec4) * 6, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);

  std::memcpy(instance_buf_.mapped, scene_.instances.data(), scene_.instances.size() * sizeof(GpuInstance));
  std::memcpy(material_buf_.mapped, scene_.materials.data(), scene_.materials.size() * sizeof(GpuMaterial));
  std::memcpy(mesh_buf_.mapped, mesh_infos_.data(), mesh_infos_.size() * sizeof(GpuMeshInfo));

  heap_.update_storage_buffer(ctx_.device, 0, instance_buf_.buffer, instance_buf_.size);
  heap_.update_storage_buffer(ctx_.device, 1, material_buf_.buffer, material_buf_.size);
  heap_.update_storage_buffer(ctx_.device, 2, frame_buf_.buffer, frame_buf_.size);
  heap_.update_storage_buffer(ctx_.device, 3, draw_buf_.buffer, draw_buf_.size);
  heap_.update_storage_buffer(ctx_.device, 4, mesh_buf_.buffer, mesh_buf_.size);
  heap_.update_storage_buffer(ctx_.device, 5, plane_buf_.buffer, plane_buf_.size);

  if (ctx_.caps.ray_query) {
    destroy_scene_accel(ctx_, alloc_, accel_);
    build_scene_accel(ctx_, alloc_, cmd_pool_,
                      std::vector<Mesh>(gpu_meshes_.begin(), gpu_meshes_.end() - 1), scene_.instances,
                      accel_);
    if (accel_.tlas) heap_.update_tlas(ctx_.device, accel_.tlas);
  }
}

void Renderer::update_frame_ubo(const Camera& camera, bool ray_shadows, bool ray_reflections) {
  GpuFrame f{};
  f.view = camera.view();
  f.proj = camera.proj();
  f.view_proj = camera.view_proj();
  f.inv_view_proj = glm::inverse(f.view_proj);
  f.camera_pos = glm::vec4(camera.position, 1);
  f.light_dir = glm::vec4(glm::normalize(glm::vec3(-0.4f, -1.0f, -0.3f)), 0);
  f.light_color = glm::vec4(4.0f, 3.8f, 3.5f, 1);
  auto splits = cpu::cascade_splits(camera.near_plane, std::min(camera.far_plane, 40.0f), int(kCascadeCount));
  for (uint32_t i = 0; i < kCascadeCount; ++i) {
    f.cascade_splits[int(i)] = splits[i].far_plane;
    f.light_vp[i] = cpu::cascade_view_proj(camera.view(), glm::radians(camera.fov_y_deg), camera.aspect,
                                           splits[i].near_plane, splits[i].far_plane,
                                           glm::vec3(f.light_dir));
  }
  f.env_ids = {ibl_.env_id, ibl_.irradiance_id, ibl_.prefilter_id, ibl_.brdf_id};
  f.shadow_id = shadow_id_;
  f.flags = 0;
  if (ray_shadows && ctx_.caps.ray_query) f.flags |= kFlagRayShadows;
  if (ray_reflections && ctx_.caps.ray_query) f.flags |= kFlagRayReflections;
  if (settings_.enable_fxaa) f.flags |= kFlagFxaa;
  f.exposure = settings_.exposure;
  f.ibl_intensity = 1.0f;
  f.screen = {float(settings_.width), float(settings_.height)};
  f.instance_count = uint32_t(scene_.instances.size());
  f.cascade_count = kCascadeCount;
  std::memcpy(frame_buf_.mapped, &f, sizeof(f));

  cpu::Frustum fr = cpu::frustum_from_view_proj(f.view_proj);
  glm::vec4 planes[6];
  for (int i = 0; i < 6; ++i) {
    planes[i] = glm::vec4(fr.planes[size_t(i)].n, fr.planes[size_t(i)].d);
  }
  std::memcpy(plane_buf_.mapped, planes, sizeof(planes));
}

void Renderer::draw(const Camera& camera, bool ray_shadows, bool ray_reflections) {
  uint32_t fi = frame_index_ % kFramesInFlight;
  VK_CHECK(vkWaitForFences(ctx_.device, 1, &fences_[fi], VK_TRUE, UINT64_MAX));
  VK_CHECK(vkResetFences(ctx_.device, 1, &fences_[fi]));

  uint32_t swap_index = 0;
  if (!settings_.headless) {
    VkResult acq = vkAcquireNextImageKHR(ctx_.device, swapchain_, UINT64_MAX, acquire_sem_[fi],
                                         VK_NULL_HANDLE, &swap_index);
    if (acq == VK_ERROR_OUT_OF_DATE_KHR) {
      return;
    }
  }

  update_frame_ubo(camera, ray_shadows, ray_reflections);
  uint32_t zero = 0;
  std::memcpy(draw_buf_.mapped, &zero, 4);

  VkCommandBuffer cmd = cmds_[fi];
  VK_CHECK(vkResetCommandBuffer(cmd, 0));
  VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
  VK_CHECK(vkBeginCommandBuffer(cmd, &bi));
  timestamps_.begin_frame(cmd);
  build_graph(cmd, swap_index);
  VK_CHECK(vkEndCommandBuffer(cmd));

  VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
  si.commandBufferCount = 1;
  si.pCommandBuffers = &cmd;
  VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  if (!settings_.headless) {
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &acquire_sem_[fi];
    si.pWaitDstStageMask = &wait_stage;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &present_sem_[fi];
  }
  VK_CHECK(vkQueueSubmit(ctx_.graphics_queue, 1, &si, fences_[fi]));
  VK_CHECK(vkWaitForFences(ctx_.device, 1, &fences_[fi], VK_TRUE, UINT64_MAX));
  timestamps_.resolve(ctx_.device, ctx_.caps.timestamp_period);

  if (!settings_.headless) {
    VkPresentInfoKHR pi{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &present_sem_[fi];
    pi.swapchainCount = 1;
    pi.pSwapchains = &swapchain_;
    pi.pImageIndices = &swap_index;
    vkQueuePresentKHR(ctx_.present_queue, &pi);
  }
  frame_index_++;
}

void Renderer::build_graph(VkCommandBuffer cmd, uint32_t swap_index) {
  graph_.reset();
  Mesh& combined = gpu_meshes_.back();
  const uint32_t instance_count = uint32_t(scene_.instances.size());
  const bool use_rt_pipe = ctx_.caps.ray_query && pipes_.pbr_rt.pipeline &&
                           ((reinterpret_cast<GpuFrame*>(frame_buf_.mapped)->flags &
                             (kFlagRayShadows | kFlagRayReflections)) != 0);

  auto bind_mesh = [&](VkCommandBuffer c) {
    VkDeviceSize off = 0;
    vkCmdBindVertexBuffers(c, 0, 1, &combined.vertices.buffer, &off);
    vkCmdBindIndexBuffer(c, combined.indices.buffer, 0, VK_INDEX_TYPE_UINT32);
    vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.pbr.layout, 0, 1, &heap_.set(), 0,
                            nullptr);
  };

  // Shadows
  for (uint32_t cascade = 0; cascade < kCascadeCount; ++cascade) {
    RgPass pass;
    pass.name = "shadow" + std::to_string(cascade);
    pass.images = {{&shadow_, RgUsage::DepthAttachment}};
    pass.execute = [=, this](VkCommandBuffer c) {
      uint32_t cw = kShadowMapSize;
      uint32_t ox = (cascade % 2) * cw;
      uint32_t oy = (cascade / 2) * cw;
      VkRenderingAttachmentInfo d = depth_att(shadow_.view, cascade == 0 ? VK_ATTACHMENT_LOAD_OP_CLEAR
                                                                        : VK_ATTACHMENT_LOAD_OP_LOAD);
      VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
      ri.renderArea = {{int32_t(ox), int32_t(oy)}, {cw, cw}};
      ri.layerCount = 1;
      ri.pDepthAttachment = &d;
      vkCmdBeginRendering(c, &ri);
      VkViewport vp{float(ox), float(oy), float(cw), float(cw), 0, 1};
      VkRect2D sc{{int32_t(ox), int32_t(oy)}, {cw, cw}};
      vkCmdSetViewport(c, 0, 1, &vp);
      vkCmdSetScissor(c, 0, 1, &sc);
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.shadow.pipeline);
      VkDeviceSize off = 0;
      vkCmdBindVertexBuffers(c, 0, 1, &combined.vertices.buffer, &off);
      vkCmdBindIndexBuffer(c, combined.indices.buffer, 0, VK_INDEX_TYPE_UINT32);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.shadow.layout, 0, 1, &heap_.set(),
                              0, nullptr);
      vkCmdPushConstants(c, pipes_.shadow.layout, VK_SHADER_STAGE_VERTEX_BIT, 0, 4, &cascade);
      for (uint32_t ii = 0; ii < instance_count; ++ii) {
        const GpuMeshInfo& mi = mesh_infos_[scene_.instances[ii].mesh];
        vkCmdDrawIndexed(c, mi.index_count, 1, mi.first_index, mi.vertex_offset, ii);
      }
      vkCmdEndRendering(c);
      timestamps_.write(c, pass.name);
    };
    graph_.add_pass(std::move(pass));
  }

  // Depth prepass
  {
    RgPass pass;
    pass.name = "depth_prepass";
    pass.images = {{&depth_, RgUsage::DepthAttachment}};
    pass.execute = [=, this](VkCommandBuffer c) {
      VkRenderingAttachmentInfo d = depth_att(depth_.view, VK_ATTACHMENT_LOAD_OP_CLEAR);
      VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
      ri.renderArea = {{0, 0}, {settings_.width, settings_.height}};
      ri.layerCount = 1;
      ri.pDepthAttachment = &d;
      vkCmdBeginRendering(c, &ri);
      set_viewport(c, settings_.width, settings_.height);
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.depth_prepass.pipeline);
      bind_mesh(c);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.depth_prepass.layout, 0, 1,
                              &heap_.set(), 0, nullptr);
      for (uint32_t ii = 0; ii < instance_count; ++ii) {
        const GpuMeshInfo& mi = mesh_infos_[scene_.instances[ii].mesh];
        vkCmdDrawIndexed(c, mi.index_count, 1, mi.first_index, mi.vertex_offset, ii);
      }
      vkCmdEndRendering(c);
      timestamps_.write(c, "depth_prepass");
    };
    graph_.add_pass(std::move(pass));
  }

  // GPU cull (frustum + optional Hi-Z). Hi-Z occlusion stays off until a depth-to-R32
  // copy path is enabled; the compute shader still performs frustum tests.
  {
    RgPass pass;
    pass.name = "cull";
    pass.images = {{&hiz_, RgUsage::ShaderRead}};
    pass.execute = [=, this](VkCommandBuffer c) {
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, pipes_.cull.pipeline);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, pipes_.cull.layout, 0, 1, &heap_.set(), 0,
                              nullptr);
      struct {
        uint32_t hiz_id;
        uint32_t enable_hiz;
        uint32_t hiz_mips;
      } pc{hiz_id_, settings_.enable_hiz ? 1u : 0u, hiz_mips_};
      vkCmdPushConstants(c, pipes_.cull.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, 12, &pc);
      vkCmdDispatch(c, (instance_count + 63) / 64, 1, 1);
      VkMemoryBarrier2 mb{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
      mb.srcStageMask = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
      mb.srcAccessMask = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT;
      mb.dstStageMask = VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
      mb.dstAccessMask = VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
      VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
      dep.memoryBarrierCount = 1;
      dep.pMemoryBarriers = &mb;
      vkCmdPipelineBarrier2(c, &dep);
      timestamps_.write(c, "cull");
    };
    graph_.add_pass(std::move(pass));
  }

  // Sky + PBR
  {
    RgPass pass;
    pass.name = "pbr";
    pass.images = {{&hdr_, RgUsage::ColorAttachment},
                   {&depth_, RgUsage::DepthAttachment},
                   {&shadow_, RgUsage::ShaderRead},
                   {&ibl_.env, RgUsage::ShaderRead},
                   {&ibl_.irradiance, RgUsage::ShaderRead},
                   {&ibl_.prefilter, RgUsage::ShaderRead},
                   {&ibl_.brdf, RgUsage::ShaderRead}};
    pass.execute = [=, this](VkCommandBuffer c) {
      VkClearValue clear{};
      clear.color = {{0.02f, 0.03f, 0.05f, 1}};
      VkRenderingAttachmentInfo col = color_att(hdr_.view, VK_ATTACHMENT_LOAD_OP_CLEAR, clear);
      VkRenderingAttachmentInfo dep = depth_att(depth_.view, VK_ATTACHMENT_LOAD_OP_LOAD);
      VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
      ri.renderArea = {{0, 0}, {settings_.width, settings_.height}};
      ri.layerCount = 1;
      ri.colorAttachmentCount = 1;
      ri.pColorAttachments = &col;
      ri.pDepthAttachment = &dep;
      vkCmdBeginRendering(c, &ri);
      set_viewport(c, settings_.width, settings_.height);
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.sky.pipeline);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.sky.layout, 0, 1, &heap_.set(), 0,
                              nullptr);
      vkCmdDraw(c, 3, 1, 0, 0);

      Pipeline& pbr = use_rt_pipe ? pipes_.pbr_rt : pipes_.pbr;
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pbr.pipeline);
      bind_mesh(c);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pbr.layout, 0, 1, &heap_.set(), 0, nullptr);
      // Indirect multi-draw of compacted commands. Count is at offset 0, commands at offset 16.
      if (vkCmdDrawIndexedIndirectCount) {
        vkCmdDrawIndexedIndirectCount(c, draw_buf_.buffer, 16, draw_buf_.buffer, 0, kMaxInstances,
                                      sizeof(DrawIndexedIndirect));
      } else {
        vkCmdDrawIndexedIndirect(c, draw_buf_.buffer, 16, kMaxInstances, sizeof(DrawIndexedIndirect));
      }
      vkCmdEndRendering(c);
      timestamps_.write(c, "pbr");
    };
    graph_.add_pass(std::move(pass));
  }

  // Tonemap
  {
    RgPass pass;
    pass.name = "tonemap";
    pass.images = {{&hdr_, RgUsage::ShaderRead}, {&ldr_, RgUsage::ColorAttachment}};
    pass.execute = [=, this](VkCommandBuffer c) {
      VkClearValue clear{};
      VkRenderingAttachmentInfo col = color_att(ldr_.view, VK_ATTACHMENT_LOAD_OP_CLEAR, clear);
      VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
      ri.renderArea = {{0, 0}, {settings_.width, settings_.height}};
      ri.layerCount = 1;
      ri.colorAttachmentCount = 1;
      ri.pColorAttachments = &col;
      vkCmdBeginRendering(c, &ri);
      set_viewport(c, settings_.width, settings_.height);
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.tonemap.pipeline);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.tonemap.layout, 0, 1, &heap_.set(),
                              0, nullptr);
      vkCmdPushConstants(c, pipes_.tonemap.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 4, &hdr_id_);
      vkCmdDraw(c, 3, 1, 0, 0);
      vkCmdEndRendering(c);
      timestamps_.write(c, "tonemap");
    };
    graph_.add_pass(std::move(pass));
  }

  GpuImage* final_ldr = &ldr_;
  if (settings_.enable_fxaa) {
    RgPass pass;
    pass.name = "fxaa";
    pass.images = {{&ldr_, RgUsage::ShaderRead}, {&ldr_fxaa_, RgUsage::ColorAttachment}};
    pass.execute = [=, this](VkCommandBuffer c) {
      VkClearValue clear{};
      VkRenderingAttachmentInfo col = color_att(ldr_fxaa_.view, VK_ATTACHMENT_LOAD_OP_CLEAR, clear);
      VkRenderingInfo ri{VK_STRUCTURE_TYPE_RENDERING_INFO};
      ri.renderArea = {{0, 0}, {settings_.width, settings_.height}};
      ri.layerCount = 1;
      ri.colorAttachmentCount = 1;
      ri.pColorAttachments = &col;
      vkCmdBeginRendering(c, &ri);
      set_viewport(c, settings_.width, settings_.height);
      vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.fxaa.pipeline);
      vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, pipes_.fxaa.layout, 0, 1, &heap_.set(), 0,
                              nullptr);
      vkCmdPushConstants(c, pipes_.fxaa.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, 4, &ldr_id_);
      vkCmdDraw(c, 3, 1, 0, 0);
      vkCmdEndRendering(c);
      timestamps_.write(c, "fxaa");
    };
    graph_.add_pass(std::move(pass));
    final_ldr = &ldr_fxaa_;
  }

  if (settings_.headless) {
    RgPass pass;
    pass.name = "readback";
    pass.images = {{final_ldr, RgUsage::TransferSrc}};
    GpuImage* src = final_ldr;
    pass.execute = [=, this](VkCommandBuffer c) {
      VkBufferImageCopy copy{};
      copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
      copy.imageExtent = {settings_.width, settings_.height, 1};
      vkCmdCopyImageToBuffer(c, src->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback_.buffer, 1, &copy);
      timestamps_.write(c, "readback");
    };
    graph_.add_pass(std::move(pass));
  } else {
    // Blit/copy to swapchain via fullscreen? Formats may differ. Use blit if possible, else draw.
    // We'll transition swapchain and blit from LDR.
    RgPass pass;
    pass.name = "present_blit";
    pass.images = {{final_ldr, RgUsage::TransferSrc}};
    GpuImage* src = final_ldr;
    pass.execute = [=, this](VkCommandBuffer c) {
      cmd_image_barrier(c, swap_images_[swap_index], VK_IMAGE_LAYOUT_UNDEFINED,
                        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_NONE,
                        VK_PIPELINE_STAGE_2_TRANSFER_BIT, VK_ACCESS_2_NONE, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                        VK_IMAGE_ASPECT_COLOR_BIT);
      VkImageBlit blit{};
      blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
      blit.srcOffsets[1] = {int32_t(settings_.width), int32_t(settings_.height), 1};
      blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
      blit.dstOffsets[1] = {int32_t(settings_.width), int32_t(settings_.height), 1};
      vkCmdBlitImage(c, src->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, swap_images_[swap_index],
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);
      cmd_image_barrier(c, swap_images_[swap_index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                        VK_IMAGE_LAYOUT_PRESENT_SRC_KHR, VK_PIPELINE_STAGE_2_TRANSFER_BIT,
                        VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_ACCESS_2_NONE,
                        VK_IMAGE_ASPECT_COLOR_BIT);
      timestamps_.write(c, "present_blit");
    };
    graph_.add_pass(std::move(pass));
  }

  graph_.compile();
  graph_.execute(cmd);
}

bool Renderer::save_ldr_png(const std::string& path) {
  cpu::ImageRGBA8 img;
  img.width = int(settings_.width);
  img.height = int(settings_.height);
  img.pixels.resize(size_t(img.width * img.height * 4));
  std::memcpy(img.pixels.data(), readback_.mapped, img.pixels.size());
  return cpu::save_png(path, img);
}

void Renderer::resize(uint32_t w, uint32_t h) {
  if (w == 0 || h == 0) return;
  vkDeviceWaitIdle(ctx_.device);
  settings_.width = w;
  settings_.height = h;
  destroy_targets();
  if (!settings_.headless) {
    destroy_swapchain();
    create_swapchain();
  }
  create_targets();
}

void Renderer::shutdown() {
  if (!initialized_) return;
  vkDeviceWaitIdle(ctx_.device);
  timestamps_.shutdown(ctx_.device);
  destroy_scene_accel(ctx_, alloc_, accel_);
  destroy_ibl(ctx_, alloc_, ibl_);
  destroy_image(ctx_, alloc_, white_);
  destroy_targets();
  destroy_swapchain();
  for (auto& m : gpu_meshes_) {
    destroy_buffer(alloc_, m.vertices);
    destroy_buffer(alloc_, m.indices);
  }
  destroy_buffer(alloc_, instance_buf_);
  destroy_buffer(alloc_, material_buf_);
  destroy_buffer(alloc_, frame_buf_);
  destroy_buffer(alloc_, draw_buf_);
  destroy_buffer(alloc_, mesh_buf_);
  destroy_buffer(alloc_, plane_buf_);
  pipes_.shutdown(ctx_.device);
  heap_.shutdown(ctx_.device);
  for (uint32_t i = 0; i < kFramesInFlight; ++i) {
    vkDestroyFence(ctx_.device, fences_[i], nullptr);
    vkDestroySemaphore(ctx_.device, acquire_sem_[i], nullptr);
    vkDestroySemaphore(ctx_.device, present_sem_[i], nullptr);
  }
  vkDestroyCommandPool(ctx_.device, cmd_pool_, nullptr);
  alloc_.shutdown();
  ctx_.destroy();
  initialized_ = false;
}

}  // namespace vre
