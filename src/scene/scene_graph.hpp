#pragma once

#include "cpu/frustum.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

namespace vre {

struct Transform {
  glm::vec3 translation{0};
  glm::quat rotation{1, 0, 0, 0};
  glm::vec3 scale{1};
  glm::mat4 local_matrix() const;
};

struct SceneNode {
  std::string name;
  int parent = -1;
  Transform local;
  glm::mat4 world{1};
  int mesh_index = -1;
  int material_index = -1;
  cpu::Aabb local_bounds{};
  std::vector<int> children;
};

class SceneGraph {
 public:
  int add_node(const std::string& name, int parent = -1);
  SceneNode& node(int i) { return nodes_[static_cast<size_t>(i)]; }
  const SceneNode& node(int i) const { return nodes_[static_cast<size_t>(i)]; }
  int size() const { return int(nodes_.size()); }
  const std::vector<SceneNode>& nodes() const { return nodes_; }
  std::vector<SceneNode>& nodes() { return nodes_; }

  void update_world_transforms();
  cpu::Aabb world_bounds(int i) const;

 private:
  std::vector<SceneNode> nodes_;
};

}  // namespace vre
