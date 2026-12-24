#include "cpu/tonemap.hpp"

#include <algorithm>
#include <cmath>

namespace vre::cpu {

glm::vec3 aces_fitted(glm::vec3 x) {
  const float a = 2.51f;
  const float b = 0.03f;
  const float c = 2.43f;
  const float d = 0.59f;
  const float e = 0.14f;
  glm::vec3 n = x * (a * x + glm::vec3(b));
  glm::vec3 dnm = x * (c * x + glm::vec3(d)) + glm::vec3(e);
  return glm::clamp(n / dnm, glm::vec3(0.0f), glm::vec3(1.0f));
}

glm::vec3 linear_to_srgb(glm::vec3 c) {
  auto f = [](float x) {
    x = std::max(x, 0.0f);
    return x <= 0.0031308f ? 12.92f * x : 1.055f * std::pow(x, 1.0f / 2.4f) - 0.055f;
  };
  return {f(c.r), f(c.g), f(c.b)};
}

glm::vec3 tonemap_aces(glm::vec3 hdr, float exposure) {
  return linear_to_srgb(aces_fitted(hdr * exposure));
}

float luma(glm::vec3 c) { return glm::dot(c, glm::vec3(0.299f, 0.587f, 0.114f)); }

}  // namespace vre::cpu
