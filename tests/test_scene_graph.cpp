#include "test_api.hpp"

#include "scene/procedural.hpp"
#include "scene/scene_graph.hpp"

void test_scene_graph() {
  vre::SceneGraph g;
  int root = g.add_node("root");
  int child = g.add_node("child", root);
  g.node(root).local.translation = {1, 0, 0};
  g.node(child).local.translation = {0, 2, 0};
  g.update_world_transforms();
  glm::vec3 wp = glm::vec3(g.node(child).world[3]);
  CHECK_NEAR(wp.x, 1.0f, 1e-5);
  CHECK_NEAR(wp.y, 2.0f, 1e-5);

  auto scene = vre::make_pbr_showcase();
  CHECK(scene.instances.size() == 26);
  CHECK(scene.mesh_vertices.size() == 2);
}
