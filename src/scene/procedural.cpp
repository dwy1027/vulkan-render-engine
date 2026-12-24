#include "scene/procedural.hpp"

#include <cmath>

namespace vre {

cpu::Aabb bounds_of(const std::vector<Vertex>& verts) {
  cpu::Aabb b;
  b.min = glm::vec3(1e30f);
  b.max = glm::vec3(-1e30f);
  for (const auto& v : verts) {
    b.min = glm::min(b.min, v.pos);
    b.max = glm::max(b.max, v.pos);
  }
  return b;
}

void make_uv_sphere(std::vector<Vertex>& verts, std::vector<uint32_t>& indices, int stacks, int slices,
                    float radius) {
  verts.clear();
  indices.clear();
  for (int y = 0; y <= stacks; ++y) {
    float v = float(y) / float(stacks);
    float phi = v * 3.14159265359f;
    for (int x = 0; x <= slices; ++x) {
      float u = float(x) / float(slices);
      float theta = u * 2.0f * 3.14159265359f;
      glm::vec3 n(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
      Vertex vert;
      vert.pos = n * radius;
      vert.nrm = n;
      vert.uv = {u, v};
      glm::vec3 t(-std::sin(theta), 0, std::cos(theta));
      vert.tangent = glm::vec4(glm::normalize(t), 1.0f);
      verts.push_back(vert);
    }
  }
  for (int y = 0; y < stacks; ++y) {
    for (int x = 0; x < slices; ++x) {
      uint32_t i0 = uint32_t(y * (slices + 1) + x);
      uint32_t i1 = i0 + uint32_t(slices + 1);
      indices.push_back(i0);
      indices.push_back(i1);
      indices.push_back(i0 + 1);
      indices.push_back(i0 + 1);
      indices.push_back(i1);
      indices.push_back(i1 + 1);
    }
  }
}

void make_plane(std::vector<Vertex>& verts, std::vector<uint32_t>& indices, float size) {
  verts = {
      {{-size, 0, -size}, {0, 1, 0}, {0, 0}, {1, 0, 0, 1}},
      {{size, 0, -size}, {0, 1, 0}, {1, 0}, {1, 0, 0, 1}},
      {{size, 0, size}, {0, 1, 0}, {1, 1}, {1, 0, 0, 1}},
      {{-size, 0, size}, {0, 1, 0}, {0, 1}, {1, 0, 0, 1}},
  };
  indices = {0, 1, 2, 0, 2, 3};
}

CpuScene make_pbr_showcase() {
  CpuScene s;
  std::vector<Vertex> sv, pv;
  std::vector<uint32_t> si, pi;
  make_uv_sphere(sv, si, 24, 32, 0.45f);
  make_plane(pv, pi, 8.0f);
  s.mesh_vertices = {sv, pv};
  s.mesh_indices = {si, pi};
  s.mesh_bounds = {bounds_of(sv), bounds_of(pv)};

  GpuMaterial ground;
  ground.base_color = {0.45f, 0.45f, 0.48f, 1};
  ground.metallic = 0.0f;
  ground.roughness = 0.7f;
  ground.albedo = 0;
  ground.metallic_roughness = 0xFFFFFFFFu;
  ground.normal = 0xFFFFFFFFu;
  ground.occlusion = 0xFFFFFFFFu;
  s.materials.push_back(ground);

  const int rows = 5;
  const int cols = 5;
  for (int y = 0; y < rows; ++y) {
    for (int x = 0; x < cols; ++x) {
      GpuMaterial m;
      float metallic = float(x) / float(cols - 1);
      float roughness = glm::clamp(float(y) / float(rows - 1), 0.05f, 1.0f);
      m.base_color = {0.9f, 0.2f, 0.15f, 1};
      if (metallic > 0.5f) m.base_color = {0.95f, 0.85f, 0.55f, 1};
      m.metallic = metallic;
      m.roughness = roughness;
      m.albedo = 0xFFFFFFFFu;
      m.metallic_roughness = 0xFFFFFFFFu;
      m.normal = 0xFFFFFFFFu;
      m.occlusion = 0xFFFFFFFFu;
      s.materials.push_back(m);

      int node = s.graph.add_node("sphere");
      auto& n = s.graph.node(node);
      n.mesh_index = 0;
      n.material_index = int(s.materials.size()) - 1;
      n.local_bounds = s.mesh_bounds[0];
      n.local.translation = {float(x - cols / 2) * 1.2f, 0.5f, float(y - rows / 2) * 1.2f};
    }
  }
  int g = s.graph.add_node("ground");
  s.graph.node(g).mesh_index = 1;
  s.graph.node(g).material_index = 0;
  s.graph.node(g).local_bounds = s.mesh_bounds[1];
  s.graph.update_world_transforms();

  for (int i = 0; i < s.graph.size(); ++i) {
    const auto& n = s.graph.node(i);
    if (n.mesh_index < 0) continue;
    GpuInstance inst;
    inst.model = n.world;
    cpu::Aabb wb = s.graph.world_bounds(i);
    cpu::Sphere sp = cpu::aabb_bounding_sphere(wb);
    inst.sphere = glm::vec4(sp.center, sp.radius);
    inst.mesh = uint32_t(n.mesh_index);
    inst.material = uint32_t(n.material_index);
    s.instances.push_back(inst);
  }
  return s;
}

}  // namespace vre
