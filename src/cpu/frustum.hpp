#pragma once

#include <glm/glm.hpp>
#include <array>

namespace vre::cpu {

struct Plane {
  glm::vec3 n{0, 1, 0};
  float d = 0;  // n·x + d = 0
};

struct Frustum {
  std::array<Plane, 6> planes;
};

struct Aabb {
  glm::vec3 min{0};
  glm::vec3 max{0};
};

struct Sphere {
  glm::vec3 center{0};
  float radius = 0;
};

// Extract frustum planes from a view-projection matrix (column-major, Vulkan clip).
Frustum frustum_from_view_proj(const glm::mat4& view_proj);

bool aabb_visible(const Frustum& f, const Aabb& box);
bool sphere_visible(const Frustum& f, const Sphere& s);

Aabb transform_aabb(const Aabb& local, const glm::mat4& model);
Sphere aabb_bounding_sphere(const Aabb& box);

}  // namespace vre::cpu
