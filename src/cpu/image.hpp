#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace vre::cpu {

struct ImageRGBA8 {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> pixels;  // RGBA
};

struct ImageDiff {
  double mean_abs = 0;
  int max_abs = 0;
  int mismatch_count = 0;
};

bool load_png(const std::string& path, ImageRGBA8& out);
bool save_png(const std::string& path, const ImageRGBA8& img);
ImageDiff compare_images(const ImageRGBA8& a, const ImageRGBA8& b, int per_channel_tolerance);
bool images_match(const ImageDiff& d, double max_mean, int max_abs);

}  // namespace vre::cpu
