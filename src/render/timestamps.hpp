#pragma once

#include "core/vk_device.hpp"

#include <string>
#include <vector>

namespace vre {

struct PassTiming {
  std::string name;
  double ms = 0;
};

class TimestampPool {
 public:
  void init(VkDeviceContext& ctx, uint32_t max_passes);
  void shutdown(VkDevice device);
  void begin_frame(VkCommandBuffer cmd);
  void write(VkCommandBuffer cmd, const std::string& name);
  void resolve(VkDevice device, float period_ns);
  const std::vector<PassTiming>& timings() const { return timings_; }
  double total_ms() const;

 private:
  VkDevice device_ = VK_NULL_HANDLE;
  VkQueryPool pool_ = VK_NULL_HANDLE;
  uint32_t max_queries_ = 0;
  uint32_t cursor_ = 0;
  std::vector<std::string> names_;
  std::vector<PassTiming> timings_;
  bool host_reset_ = false;
};

}  // namespace vre
