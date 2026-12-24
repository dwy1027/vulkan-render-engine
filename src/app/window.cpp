#include "app/window.hpp"

#include "core/log.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace vre {

bool Window::create(uint32_t w, uint32_t h, const char* title) {
  if (!glfwInit()) {
    log_error("glfwInit failed");
    return false;
  }
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  window_ = glfwCreateWindow(int(w), int(h), title, nullptr, nullptr);
  if (!window_) {
    log_error("glfwCreateWindow failed");
    return false;
  }
  width_ = w;
  height_ = h;
  glfwSetWindowUserPointer(window_, this);
  glfwSetFramebufferSizeCallback(window_, [](GLFWwindow* win, int nw, int nh) {
    auto* self = static_cast<Window*>(glfwGetWindowUserPointer(win));
    self->width_ = uint32_t(nw);
    self->height_ = uint32_t(nh);
    self->resized_ = true;
  });
  return true;
}

void Window::destroy() {
  if (window_) glfwDestroyWindow(window_);
  window_ = nullptr;
  glfwTerminate();
}

bool Window::should_close() const { return window_ ? glfwWindowShouldClose(window_) : true; }
void Window::poll() { glfwPollEvents(); }

}  // namespace vre
