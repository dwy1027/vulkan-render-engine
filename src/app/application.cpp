#include "app/application.hpp"

#include "app/imgui_layer.hpp"
#include "app/window.hpp"
#include "core/log.hpp"
#include "render/renderer.hpp"
#include "scene/camera.hpp"
#include "scene/gltf_loader.hpp"
#include "scene/procedural.hpp"

#include <GLFW/glfw3.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace vre {

int run_application(const AppConfig& cfg) {
  log_reset_errors();
  std::filesystem::create_directories(cfg.out_dir);

  Window window;
  GLFWwindow* glfw_win = nullptr;
  if (!cfg.headless) {
    if (!window.create(cfg.width, cfg.height, "vulkan-render-engine")) {
      log_warn("window creation failed; falling back to headless");
    } else {
      glfw_win = window.handle();
    }
  }

  RendererSettings rs;
  rs.headless = cfg.headless || glfw_win == nullptr;
  rs.validation = cfg.validation;
  rs.enable_rt = cfg.enable_rt;
  rs.width = cfg.width;
  rs.height = cfg.height;
  rs.enable_fxaa = true;
  rs.enable_hiz = false;  // Hi-Z mip chain is generated; occlusion is optional and off for golden stability

  Renderer renderer;
  renderer.init(rs, rs.headless ? nullptr : glfw_win);

  CpuScene scene;
  if (!cfg.gltf_path.empty()) {
    if (!load_gltf_scene(cfg.gltf_path, scene)) {
      log_warn("glTF load failed, using procedural showcase");
      scene = make_pbr_showcase();
    }
  } else {
    scene = make_pbr_showcase();
  }
  renderer.set_scene(scene);

  Camera camera;
  camera.aspect = float(rs.width) / float(rs.height);
  camera.look_at({0.0f, 2.2f, 7.5f}, {0.0f, 0.4f, 0.0f});

  ImGuiLayer ui;
  bool ray_shadows = false;
  bool ray_reflections = false;
  if (!rs.headless) {
    ui.init(renderer.context(), glfw_win, VK_FORMAT_B8G8R8A8_UNORM);
  }

  auto t0 = std::chrono::steady_clock::now();
  uint32_t frames = rs.headless ? cfg.frames : 0;
  uint32_t i = 0;
  double last_cpu_ms = 0;
  while (rs.headless ? (i < frames) : !window.should_close()) {
    auto f0 = std::chrono::steady_clock::now();
    if (!rs.headless) {
      window.poll();
      if (window.resized()) {
        renderer.resize(window.width(), window.height());
        camera.aspect = float(window.width()) / float(std::max(window.height(), 1u));
        window.clear_resized();
      }
      if (glfwGetKey(glfw_win, GLFW_KEY_ESCAPE) == GLFW_PRESS) break;
      float speed = 0.08f;
      glm::vec3 move{0};
      if (glfwGetKey(glfw_win, GLFW_KEY_W) == GLFW_PRESS) move.z += speed;
      if (glfwGetKey(glfw_win, GLFW_KEY_S) == GLFW_PRESS) move.z -= speed;
      if (glfwGetKey(glfw_win, GLFW_KEY_A) == GLFW_PRESS) move.x -= speed;
      if (glfwGetKey(glfw_win, GLFW_KEY_D) == GLFW_PRESS) move.x += speed;
      camera.move_local(move);
      ui.begin();
      ui.draw_debug(renderer.last_timings(), renderer.last_gpu_ms(),
                    renderer.context().caps.device_name.c_str(), renderer.rt_available(), ray_shadows,
                    ray_reflections, rs.exposure);
    }
    renderer.draw(camera, ray_shadows, ray_reflections);
    if (rs.headless) {
      char name[64];
      std::snprintf(name, sizeof(name), "frame_%04u.png", i);
      auto path = (std::filesystem::path(cfg.out_dir) / name).string();
      renderer.save_ldr_png(path);
      log_info("wrote %s (gpu %.3f ms, software rasterizer timings are not representative)", path.c_str(),
               renderer.last_gpu_ms());
    }
    auto f1 = std::chrono::steady_clock::now();
    last_cpu_ms = std::chrono::duration<double, std::milli>(f1 - f0).count();
    ++i;
  }
  auto t1 = std::chrono::steady_clock::now();
  double total_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

  std::string timings_path = cfg.timings_path.empty() ? (std::filesystem::path(cfg.out_dir) / "timings.txt").string()
                                                      : cfg.timings_path;
  {
    std::ofstream out(timings_path);
    out << "device: " << renderer.context().caps.device_name << "\n";
    out << "driver: " << renderer.context().caps.driver_name << "\n";
    out << "frames: " << i << "\n";
    out << "cpu_wall_ms_total: " << total_ms << "\n";
    out << "cpu_wall_ms_last: " << last_cpu_ms << "\n";
    out << "gpu_timestamp_ms_last: " << renderer.last_gpu_ms() << "\n";
    out << "note: GPU timestamps on llvmpipe/lavapipe are software rasterizer, not representative\n";
    for (const auto& t : renderer.last_timings()) {
      out << "pass " << t.name << ": " << t.ms << " ms\n";
    }
    out << "validation_errors: " << renderer.context().validation_errors << "\n";
    out << "validation_warnings: " << renderer.context().validation_warnings << "\n";
  }

  int verr = renderer.context().validation_errors;
  if (!rs.headless) ui.shutdown(renderer.context().device);
  renderer.shutdown();
  if (!rs.headless) window.destroy();

  if (cfg.validation && verr > 0) {
    log_error("validation reported %d errors", verr);
    return 2;
  }
  if (log_error_count() > 0) {
    return 1;
  }
  return 0;
}

}  // namespace vre
