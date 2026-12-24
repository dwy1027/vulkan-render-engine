#include "scene/scene_graph.hpp"

#include <glm/gtc/matrix_transform.hpp>

namespace vre {

glm::mat4 Transform::local_matrix() const {
  glm::mat4 t = glm::translate(glm::mat4(1.0f), translation);
  glm::mat4 r = glm::mat4_cast(rotation);
  glm::mat4 s = glm::scale(glm::mat4(1.0f), scale);
  return t * r * s;
}

int SceneGraph::add_node(const std::string& name, int parent) {
  SceneNode n;
  n.name = name;
  n.parent = parent;
  int idx = int(nodes_.size());
  nodes_.push_back(n);
  if (parent >= 0) {
    nodes_[static_cast<size_t>(parent)].children.push_back(idx);
  }
  return idx;
}

void SceneGraph::update_world_transforms() {
  for (size_t i = 0; i < nodes_.size(); ++i) {
    glm::mat4 local = nodes_[i].local.local_matrix();
    if (nodes_[i].parent >= 0) {
      nodes_[i].world = nodes_[static_cast<size_t>(nodes_[i].parent)].world * local;
    } else {
      nodes_[i].world = local;
    }
  }
}

cpu::Aabb SceneGraph::world_bounds(int i) const {
  return cpu::transform_aabb(nodes_[static_cast<size_t>(i)].local_bounds,
                             nodes_[static_cast<size_t>(i)].world);
}

}  // namespace vre
