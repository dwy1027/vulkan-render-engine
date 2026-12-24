#include "test_api.hpp"

#include "cpu/tonemap.hpp"

void test_tonemap() {
  glm::vec3 black = vre::cpu::tonemap_aces(glm::vec3(0), 1.0f);
  CHECK_NEAR(black.x, 0.0f, 1e-5);
  glm::vec3 bright = vre::cpu::tonemap_aces(glm::vec3(8), 1.0f);
  CHECK(bright.x > 0.7f && bright.x <= 1.0f);
  CHECK(vre::cpu::luma(glm::vec3(1, 1, 1)) > 0.9f);
}
