#include "test_api.hpp"

#include "cpu/image.hpp"

#include <filesystem>

void test_image() {
  vre::cpu::ImageRGBA8 a;
  a.width = 2;
  a.height = 2;
  a.pixels = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255};
  auto path = (std::filesystem::temp_directory_path() / "vre_test.png").string();
  CHECK(vre::cpu::save_png(path, a));
  vre::cpu::ImageRGBA8 b;
  CHECK(vre::cpu::load_png(path, b));
  auto d = vre::cpu::compare_images(a, b, 0);
  CHECK(d.max_abs == 0);
  CHECK(vre::cpu::images_match(d, 0.0, 0));
}
