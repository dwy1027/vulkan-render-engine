#include "test_api.hpp"

#include "cpu/brdf.hpp"

void test_brdf() {
  using namespace vre::cpu;
  CHECK_NEAR(distribution_ggx(1.0f, 1.0f), 1.0f / 3.14159265f, 1e-4);
  CHECK(geometry_smith(1.0f, 1.0f, 0.5f) > 0.0f);
  auto f = fresnel_schlick(1.0f, glm::vec3(0.04f));
  CHECK_NEAR(f.x, 0.04f, 1e-5);

  glm::vec3 n(0, 1, 0), v(0, 1, 0), l(0, 1, 0);
  glm::vec3 dielectric = eval_brdf(n, v, l, glm::vec3(0.8f), 0.0f, 0.5f);
  glm::vec3 metal = eval_brdf(n, v, l, glm::vec3(0.8f), 1.0f, 0.2f);
  CHECK(dielectric.x > 0.0f);
  CHECK(metal.x > 0.0f);

  glm::vec2 lut = integrate_brdf(0.8f, 0.3f, 128);
  CHECK(lut.x >= 0.0f && lut.x <= 1.5f);
  CHECK(lut.y >= 0.0f && lut.y <= 1.0f);

  glm::vec3 ibl = eval_ibl(n, v, glm::vec3(0.8f), 0.0f, 0.5f, glm::vec3(0.2f), glm::vec3(0.3f), lut);
  CHECK(ibl.x > 0.0f);
}
