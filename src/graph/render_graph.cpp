#include "graph/render_graph.hpp"

#include <unordered_map>

namespace vre {

RgResourceState state_for_usage(RgUsage usage, bool depth) {
  RgResourceState s;
  switch (usage) {
    case RgUsage::ColorAttachment:
      s.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
      s.stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
      s.access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
      break;
    case RgUsage::DepthAttachment:
      s.layout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
      s.stage = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
      s.access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
      break;
    case RgUsage::ShaderRead:
      s.layout = depth ? VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
      s.stage = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
      s.access = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
      break;
    case RgUsage::ShaderWrite:
    case RgUsage::Storage:
      s.layout = VK_IMAGE_LAYOUT_GENERAL;
      s.stage = VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
      s.access = VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT | VK_ACCESS_2_SHADER_STORAGE_READ_BIT;
      break;
    case RgUsage::TransferSrc:
      s.layout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
      s.stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
      s.access = VK_ACCESS_2_TRANSFER_READ_BIT;
      break;
    case RgUsage::TransferDst:
      s.layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
      s.stage = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
      s.access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
      break;
    case RgUsage::IndirectArgs:
      s.layout = VK_IMAGE_LAYOUT_GENERAL;
      s.stage = VK_PIPELINE_STAGE_2_DRAW_INDIRECT_BIT;
      s.access = VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT;
      break;
  }
  return s;
}

void RenderGraph::reset() { passes_.clear(); }

void RenderGraph::add_pass(RgPass pass) { passes_.push_back(std::move(pass)); }

void RenderGraph::compile() {
  // Barriers are emitted at execute time from tracked layouts; compile currently
  // validates that every pass has a name.
  for (auto& p : passes_) {
    if (p.name.empty()) {
      p.name = "unnamed";
    }
  }
}

void RenderGraph::execute(VkCommandBuffer cmd) {
  for (auto& pass : passes_) {
    std::vector<VkImageMemoryBarrier2> barriers;
    barriers.reserve(pass.images.size());
    for (auto& ref : pass.images) {
      if (!ref.image) continue;
      bool depth = (ref.image->aspect & VK_IMAGE_ASPECT_DEPTH_BIT) != 0;
      RgResourceState dst = state_for_usage(ref.usage, depth);
      if (ref.image->layout == dst.layout && ref.image->layout != VK_IMAGE_LAYOUT_UNDEFINED) {
        continue;
      }
      VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
      if (ref.image->layout == VK_IMAGE_LAYOUT_UNDEFINED) {
        b.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
        b.srcAccessMask = VK_ACCESS_2_NONE;
      } else {
        // Conservative previous state from current layout.
        bool prev_depth = depth;
        RgUsage prev = RgUsage::ShaderRead;
        if (ref.image->layout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) prev = RgUsage::ColorAttachment;
        else if (ref.image->layout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL) prev = RgUsage::DepthAttachment;
        else if (ref.image->layout == VK_IMAGE_LAYOUT_GENERAL) prev = RgUsage::Storage;
        else if (ref.image->layout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) prev = RgUsage::TransferSrc;
        else if (ref.image->layout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) prev = RgUsage::TransferDst;
        else if (ref.image->layout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL ||
                 ref.image->layout == VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL)
          prev = RgUsage::ShaderRead;
        RgResourceState src = state_for_usage(prev, prev_depth);
        b.srcStageMask = src.stage;
        b.srcAccessMask = src.access;
      }
      b.dstStageMask = dst.stage;
      b.dstAccessMask = dst.access;
      b.oldLayout = ref.image->layout;
      b.newLayout = dst.layout;
      b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
      b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
      b.image = ref.image->image;
      b.subresourceRange = {ref.image->aspect, 0, ref.image->mip_levels, 0, ref.image->layers};
      barriers.push_back(b);
      ref.image->layout = dst.layout;
    }
    if (!barriers.empty()) {
      VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
      dep.imageMemoryBarrierCount = uint32_t(barriers.size());
      dep.pImageMemoryBarriers = barriers.data();
      vkCmdPipelineBarrier2(cmd, &dep);
    }
    if (pass.execute) {
      pass.execute(cmd);
    }
  }
}

}  // namespace vre
