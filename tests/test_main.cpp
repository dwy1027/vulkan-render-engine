#include "test_api.hpp"

#include <cstdio>

int main() {
  test_brdf();
  test_frustum();
  test_tonemap();
  test_csm();
  test_scene_graph();
  test_hiz();
  test_image();
  test_render_graph();
  std::printf("%d checks, %d failures\n", g_checks, g_fails);
  return g_fails ? 1 : 0;
}
