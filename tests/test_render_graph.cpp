#include "test_api.hpp"

#include "graph/render_graph.hpp"

void test_render_graph() {
  auto color = vre::state_for_usage(vre::RgUsage::ColorAttachment, false);
  CHECK(color.layout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
  auto depth = vre::state_for_usage(vre::RgUsage::DepthAttachment, true);
  CHECK(depth.layout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
  auto read = vre::state_for_usage(vre::RgUsage::ShaderRead, true);
  CHECK(read.layout == VK_IMAGE_LAYOUT_DEPTH_READ_ONLY_OPTIMAL);

  vre::RenderGraph g;
  vre::RgPass p;
  p.name = "noop";
  p.execute = [](VkCommandBuffer) {};
  g.add_pass(p);
  g.compile();
  CHECK(g.passes().size() == 1);
}
