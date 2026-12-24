#pragma once

#include <cstdint>
#include <vector>

namespace vre::cpu {

// CPU Hi-Z: max-depth mip chain. depths are linear array, row-major, size w*h.
struct HiZ {
  int width = 0;
  int height = 0;
  std::vector<std::vector<float>> mips;  // mips[0] is full resolution
};

HiZ build_hiz(const float* depth, int width, int height);

// Conservative occlusion test: returns true if the AABB is occluded.
// ndc_min/max are in [0,1] screen UV with depth in [0,1] (0 = near).
bool hiz_occluded(const HiZ& hiz, float u0, float v0, float u1, float v1, float nearest_depth);

}  // namespace vre::cpu
