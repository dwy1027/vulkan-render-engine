#include "test_api.hpp"

#include "cpu/hiz.hpp"

#include <vector>

void test_hiz() {
  const int w = 8, h = 8;
  std::vector<float> depth(w * h, 0.9f);
  // Near occluder in the top-left 4x4
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x) depth[y * w + x] = 0.2f;
  auto hiz = vre::cpu::build_hiz(depth.data(), w, h);
  CHECK(hiz.mips.size() >= 3);
  CHECK(vre::cpu::hiz_occluded(hiz, 0.0f, 0.0f, 0.4f, 0.4f, 0.5f));
  CHECK(!vre::cpu::hiz_occluded(hiz, 0.0f, 0.0f, 0.4f, 0.4f, 0.1f));
}
