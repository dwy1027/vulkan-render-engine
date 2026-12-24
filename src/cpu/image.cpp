#include "cpu/image.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace vre::cpu {

bool load_png(const std::string& path, ImageRGBA8& out) {
  int w = 0, h = 0, n = 0;
  unsigned char* data = stbi_load(path.c_str(), &w, &h, &n, 4);
  if (!data) {
    return false;
  }
  out.width = w;
  out.height = h;
  out.pixels.assign(data, data + w * h * 4);
  stbi_image_free(data);
  return true;
}

bool save_png(const std::string& path, const ImageRGBA8& img) {
  return stbi_write_png(path.c_str(), img.width, img.height, 4, img.pixels.data(), img.width * 4) != 0;
}

ImageDiff compare_images(const ImageRGBA8& a, const ImageRGBA8& b, int per_channel_tolerance) {
  ImageDiff d;
  if (a.width != b.width || a.height != b.height || a.pixels.size() != b.pixels.size()) {
    d.max_abs = 255;
    d.mean_abs = 255;
    d.mismatch_count = std::max(a.width * a.height, 1);
    return d;
  }
  double sum = 0;
  int count = int(a.pixels.size());
  for (int i = 0; i < count; ++i) {
    int delta = std::abs(int(a.pixels[static_cast<size_t>(i)]) - int(b.pixels[static_cast<size_t>(i)]));
    sum += delta;
    d.max_abs = std::max(d.max_abs, delta);
    if (delta > per_channel_tolerance) {
      ++d.mismatch_count;
    }
  }
  d.mean_abs = count ? sum / double(count) : 0.0;
  return d;
}

bool images_match(const ImageDiff& d, double max_mean, int max_abs) {
  return d.mean_abs <= max_mean && d.max_abs <= max_abs;
}

}  // namespace vre::cpu
