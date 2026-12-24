#include "test_api.hpp"

#include "cpu/csm.hpp"
#include "scene/camera.hpp"

void test_csm() {
  auto splits = vre::cpu::cascade_splits(0.1f, 40.0f, 4, 0.75f);
  CHECK(splits.size() == 4);
  CHECK_NEAR(splits.front().near_plane, 0.1f, 1e-5);
  CHECK_NEAR(splits.back().far_plane, 40.0f, 1e-4);
  for (size_t i = 1; i < splits.size(); ++i) {
    CHECK(splits[i].near_plane <= splits[i].far_plane);
    CHECK(splits[i].far_plane > splits[i - 1].far_plane);
  }
  vre::Camera cam;
  cam.look_at({0, 2, 6}, {0, 0, 0});
  glm::mat4 vp = vre::cpu::cascade_view_proj(cam.view(), glm::radians(60.0f), 1.0f, splits[0].near_plane,
                                             splits[0].far_plane, glm::normalize(glm::vec3(-0.4f, -1, -0.3f)));
  CHECK(std::isfinite(vp[0][0]));
}
