#pragma once

#include "render/gpu_types.hpp"
#include "rhi/resources.hpp"
#include "scene/scene_graph.hpp"

#include <vector>

namespace vre {

struct CpuScene {
  SceneGraph graph;
  std::vector<std::vector<Vertex>> mesh_vertices;
  std::vector<std::vector<uint32_t>> mesh_indices;
  std::vector<cpu::Aabb> mesh_bounds;
  std::vector<GpuMaterial> materials;
  std::vector<GpuInstance> instances;
};

void make_uv_sphere(std::vector<Vertex>& verts, std::vector<uint32_t>& indices, int stacks, int slices,
                    float radius);
void make_plane(std::vector<Vertex>& verts, std::vector<uint32_t>& indices, float size);
cpu::Aabb bounds_of(const std::vector<Vertex>& verts);

// Classic metallic-roughness sphere grid plus a ground plane.
CpuScene make_pbr_showcase();

}  // namespace vre
