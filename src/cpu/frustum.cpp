#include "cpu/frustum.hpp"

#include <algorithm>
#include <cmath>

namespace vre::cpu {
namespace {
Plane normalize_plane(glm::vec4 p) {
  glm::vec3 n(p);
  float len = glm::length(n);
  if (len < 1e-8f) {
    return {};
  }
  return {n / len, p.w / len};
}
}  // namespace

Frustum frustum_from_view_proj(const glm::mat4& m) {
  // GLM is column-major: row i is (m[0][i], m[1][i], m[2][i], m[3][i]).
  auto row = [&](int i) { return glm::vec4(m[0][i], m[1][i], m[2][i], m[3][i]); };
  glm::vec4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
  Frustum f;
  f.planes[0] = normalize_plane(r3 + r0);  // left
  f.planes[1] = normalize_plane(r3 - r0);  // right
  f.planes[2] = normalize_plane(r3 + r1);  // bottom
  f.planes[3] = normalize_plane(r3 - r1);  // top
  f.planes[4] = normalize_plane(r2);       // near (Vulkan 0..1)
  f.planes[5] = normalize_plane(r3 - r2);  // far
  return f;
}

bool aabb_visible(const Frustum& f, const Aabb& box) {
  for (const Plane& p : f.planes) {
    glm::vec3 positive = {
        p.n.x >= 0 ? box.max.x : box.min.x,
        p.n.y >= 0 ? box.max.y : box.min.y,
        p.n.z >= 0 ? box.max.z : box.min.z,
    };
    if (glm::dot(p.n, positive) + p.d < 0.0f) {
      return false;
    }
  }
  return true;
}

bool sphere_visible(const Frustum& f, const Sphere& s) {
  for (const Plane& p : f.planes) {
    if (glm::dot(p.n, s.center) + p.d < -s.radius) {
      return false;
    }
  }
  return true;
}

Aabb transform_aabb(const Aabb& local, const glm::mat4& model) {
  glm::vec3 corners[8] = {
      {local.min.x, local.min.y, local.min.z}, {local.max.x, local.min.y, local.min.z},
      {local.min.x, local.max.y, local.min.z}, {local.max.x, local.max.y, local.min.z},
      {local.min.x, local.min.y, local.max.z}, {local.max.x, local.min.y, local.max.z},
      {local.min.x, local.max.y, local.max.z}, {local.max.x, local.max.y, local.max.z},
  };
  Aabb out;
  out.min = glm::vec3(1e30f);
  out.max = glm::vec3(-1e30f);
  for (auto c : corners) {
    glm::vec3 w = glm::vec3(model * glm::vec4(c, 1.0f));
    out.min = glm::min(out.min, w);
    out.max = glm::max(out.max, w);
  }
  return out;
}

Sphere aabb_bounding_sphere(const Aabb& box) {
  Sphere s;
  s.center = 0.5f * (box.min + box.max);
  s.radius = glm::length(box.max - s.center);
  return s;
}

}  // namespace vre::cpu
