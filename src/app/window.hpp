#pragma once

#include <cstdint>

struct GLFWwindow;

namespace vre {

class Window {
 public:
  bool create(uint32_t w, uint32_t h, const char* title);
  void destroy();
  bool should_close() const;
  void poll();
  GLFWwindow* handle() const { return window_; }
  uint32_t width() const { return width_; }
  uint32_t height() const { return height_; }
  bool resized() const { return resized_; }
  void clear_resized() { resized_ = false; }

 private:
  GLFWwindow* window_ = nullptr;
  uint32_t width_ = 0;
  uint32_t height_ = 0;
  bool resized_ = false;
};

}  // namespace vre
