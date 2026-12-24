#include "render/timestamps.hpp"

#include "core/vk_check.hpp"

namespace vre {

void TimestampPool::init(VkDeviceContext& ctx, uint32_t max_passes) {
  device_ = ctx.device;
  max_queries_ = max_passes + 1;
  host_reset_ = ctx.caps.host_query_reset;
  VkQueryPoolCreateInfo ci{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
  ci.queryType = VK_QUERY_TYPE_TIMESTAMP;
  ci.queryCount = max_queries_;
  VK_CHECK(vkCreateQueryPool(ctx.device, &ci, nullptr, &pool_));
}

void TimestampPool::shutdown(VkDevice device) {
  if (pool_) vkDestroyQueryPool(device, pool_, nullptr);
  pool_ = VK_NULL_HANDLE;
}

void TimestampPool::begin_frame(VkCommandBuffer cmd) {
  cursor_ = 0;
  names_.clear();
  if (host_reset_ && vkResetQueryPool) {
    vkResetQueryPool(device_, pool_, 0, max_queries_);
  } else {
    vkCmdResetQueryPool(cmd, pool_, 0, max_queries_);
  }
  vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, pool_, cursor_++);
}

void TimestampPool::write(VkCommandBuffer cmd, const std::string& name) {
  if (cursor_ >= max_queries_) return;
  names_.push_back(name);
  vkCmdWriteTimestamp2(cmd, VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT, pool_, cursor_++);
}

void TimestampPool::resolve(VkDevice device, float period_ns) {
  timings_.clear();
  if (cursor_ < 2) return;
  std::vector<uint64_t> data(cursor_, 0);
  VkResult r = vkGetQueryPoolResults(device, pool_, 0, cursor_, data.size() * sizeof(uint64_t), data.data(),
                                     sizeof(uint64_t), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
  if (r != VK_SUCCESS) return;
  for (uint32_t i = 1; i < cursor_; ++i) {
    PassTiming t;
    t.name = names_[i - 1];
    uint64_t dt = data[i] > data[i - 1] ? data[i] - data[i - 1] : 0;
    t.ms = double(dt) * double(period_ns) * 1e-6;
    timings_.push_back(t);
  }
}

double TimestampPool::total_ms() const {
  double s = 0;
  for (auto& t : timings_) s += t.ms;
  return s;
}

}  // namespace vre
