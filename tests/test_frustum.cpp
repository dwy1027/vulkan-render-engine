#include "test_api.hpp"

#include "cpu/frustum.hpp"
#include "scene/camera.hpp"

#include <glm/gtc/matrix_transform.hpp>

void test_frustum() {
  vre::Camera cam;
  cam.look_at({0, 0, 5}, {0, 0, 0});
  cam.aspect = 1.0f;
  auto f = vre::cpu::frustum_from_view_proj(cam.view_proj());
  vre::cpu::Sphere inside{{0, 0, 0}, 0.5f};
  vre::cpu::Sphere outside{{0, 0, 50}, 0.5f};
  CHECK(vre::cpu::sphere_visible(f, inside));
  CHECK(!vre::cpu::sphere_visible(f, outside));

  vre::cpu::Aabb box{{-0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}};
  CHECK(vre::cpu::aabb_visible(f, box));
  glm::mat4 model = glm::translate(glm::mat4(1), glm::vec3(0, 0, 40));
  auto world = vre::cpu::transform_aabb(box, model);
  CHECK(!vre::cpu::aabb_visible(f, world));
}
