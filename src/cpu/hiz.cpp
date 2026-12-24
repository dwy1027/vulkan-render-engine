#include "cpu/hiz.hpp"

#include <algorithm>
#include <cmath>

namespace vre::cpu {

HiZ build_hiz(const float* depth, int width, int height) {
  HiZ hiz;
  hiz.width = width;
  hiz.height = height;
  hiz.mips.emplace_back(depth, depth + width * height);
  int w = width, h = height;
  while (w > 1 || h > 1) {
    int nw = std::max(1, w / 2);
    int nh = std::max(1, h / 2);
    const auto& src = hiz.mips.back();
    std::vector<float> dst(static_cast<size_t>(nw * nh), 0.0f);
    for (int y = 0; y < nh; ++y) {
      for (int x = 0; x < nw; ++x) {
        float m = 0.0f;
        for (int oy = 0; oy < 2; ++oy) {
          for (int ox = 0; ox < 2; ++ox) {
            int sx = std::min(w - 1, x * 2 + ox);
            int sy = std::min(h - 1, y * 2 + oy);
            m = std::max(m, src[static_cast<size_t>(sy * w + sx)]);
          }
        }
        dst[static_cast<size_t>(y * nw + x)] = m;
      }
    }
    hiz.mips.push_back(std::move(dst));
    w = nw;
    h = nh;
  }
  return hiz;
}

bool hiz_occluded(const HiZ& hiz, float u0, float v0, float u1, float v1, float nearest_depth) {
  if (hiz.mips.empty()) {
    return false;
  }
  u0 = std::clamp(u0, 0.0f, 1.0f);
  v0 = std::clamp(v0, 0.0f, 1.0f);
  u1 = std::clamp(u1, 0.0f, 1.0f);
  v1 = std::clamp(v1, 0.0f, 1.0f);
  if (u1 < u0) std::swap(u0, u1);
  if (v1 < v0) std::swap(v0, v1);
  float du = std::max(u1 - u0, 1e-6f);
  float dv = std::max(v1 - v0, 1e-6f);
  float footprint = std::max(du * float(hiz.width), dv * float(hiz.height));
  int mip = std::clamp(int(std::floor(std::log2(std::max(footprint, 1.0f)))), 0,
                       int(hiz.mips.size()) - 1);
  int mw = std::max(1, hiz.width >> mip);
  int mh = std::max(1, hiz.height >> mip);
  int x0 = std::clamp(int(u0 * float(mw)), 0, mw - 1);
  int y0 = std::clamp(int(v0 * float(mh)), 0, mh - 1);
  int x1 = std::clamp(int(u1 * float(mw)), 0, mw - 1);
  int y1 = std::clamp(int(v1 * float(mh)), 0, mh - 1);
  const auto& m = hiz.mips[static_cast<size_t>(mip)];
  float farthest = 0.0f;
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      farthest = std::max(farthest, m[static_cast<size_t>(y * mw + x)]);
    }
  }
  // Reverse-Z is not used; larger depth is farther. Occluded if nearest point is behind Hi-Z max? 
  // Conservative: if the closest possible depth of the object is greater (farther) than the
  // farthest occluder in the footprint, the object is fully behind.
  return nearest_depth > farthest + 1e-5f;
}

}  // namespace vre::cpu
