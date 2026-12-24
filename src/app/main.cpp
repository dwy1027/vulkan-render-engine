#include "app/application.hpp"
#include "core/log.hpp"

#include <cstdint>
#include <cstring>
#include <string>

static void usage() {
  vre::log_info(
      "usage: vre [--headless] [--frames N] [--width W] [--height H] [--out DIR] [--gltf PATH] "
      "[--validation] [--rt]");
}

int main(int argc, char** argv) {
  vre::AppConfig cfg;
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    auto next = [&]() -> const char* { return (i + 1 < argc) ? argv[++i] : ""; };
    if (a == "--headless") cfg.headless = true;
    else if (a == "--frames") cfg.frames = uint32_t(std::stoul(next()));
    else if (a == "--width") cfg.width = uint32_t(std::stoul(next()));
    else if (a == "--height") cfg.height = uint32_t(std::stoul(next()));
    else if (a == "--out") cfg.out_dir = next();
    else if (a == "--gltf") cfg.gltf_path = next();
    else if (a == "--validation") cfg.validation = true;
    else if (a == "--rt") cfg.enable_rt = true;
    else if (a == "--help") {
      usage();
      return 0;
    } else {
      usage();
      return 1;
    }
  }
  try {
    return vre::run_application(cfg);
  } catch (const std::exception& e) {
    vre::log_error("fatal: %s", e.what());
    return 1;
  }
}
