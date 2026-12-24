#pragma once

#include <cstdint>
#include <string>

namespace vre {

struct AppConfig {
  bool headless = false;
  bool validation = false;
  bool enable_rt = false;
  uint32_t frames = 1;
  uint32_t width = 1280;
  uint32_t height = 720;
  std::string out_dir = "results/headless";
  std::string gltf_path;
  std::string timings_path;
};

int run_application(const AppConfig& cfg);

}  // namespace vre
