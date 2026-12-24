#pragma once

#include "rhi/resources.hpp"

#include <functional>
#include <string>
#include <vector>

namespace vre {

enum class RgUsage {
  ColorAttachment,
  DepthAttachment,
  ShaderRead,
  ShaderWrite,
  TransferSrc,
  TransferDst,
  Storage,
  IndirectArgs,
};

struct RgResourceState {
  VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
  VkPipelineStageFlags2 stage = VK_PIPELINE_STAGE_2_NONE;
  VkAccessFlags2 access = VK_ACCESS_2_NONE;
};

RgResourceState state_for_usage(RgUsage usage, bool depth);

struct RgImageRef {
  GpuImage* image = nullptr;
  RgUsage usage = RgUsage::ShaderRead;
};

struct RgPass {
  std::string name;
  std::vector<RgImageRef> images;
  std::function<void(VkCommandBuffer)> execute;
};

// Frame graph: records passes and inserts synchronization2 barriers automatically
// from declared resource usages (O'Donnell, GDC 2017 FrameGraph).
class RenderGraph {
 public:
  void reset();
  void add_pass(RgPass pass);
  void compile();
  void execute(VkCommandBuffer cmd);

  const std::vector<RgPass>& passes() const { return passes_; }

 private:
  std::vector<RgPass> passes_;
};

}  // namespace vre
