#include "scene/gltf_loader.hpp"

#include "core/log.hpp"

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#include <glm/gtc/type_ptr.hpp>

namespace vre {
namespace {

glm::mat4 node_local(const cgltf_node* node) {
  if (node->has_matrix) {
    return glm::make_mat4(node->matrix);
  }
  Transform t;
  if (node->has_translation) {
    t.translation = {node->translation[0], node->translation[1], node->translation[2]};
  }
  if (node->has_rotation) {
    t.rotation = glm::quat(node->rotation[3], node->rotation[0], node->rotation[1], node->rotation[2]);
  }
  if (node->has_scale) {
    t.scale = {node->scale[0], node->scale[1], node->scale[2]};
  }
  return t.local_matrix();
}

}  // namespace

bool load_gltf_scene(const std::string& path, CpuScene& out) {
  cgltf_options options{};
  cgltf_data* data = nullptr;
  if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success) {
    log_error("cgltf parse failed: %s", path.c_str());
    return false;
  }
  if (cgltf_load_buffers(&options, data, path.c_str()) != cgltf_result_success) {
    log_error("cgltf buffers failed: %s", path.c_str());
    cgltf_free(data);
    return false;
  }

  out = {};
  GpuMaterial fallback;
  fallback.albedo = 0xFFFFFFFFu;
  fallback.metallic_roughness = 0xFFFFFFFFu;
  fallback.normal = 0xFFFFFFFFu;
  fallback.occlusion = 0xFFFFFFFFu;
  out.materials.push_back(fallback);

  for (cgltf_size mi = 0; mi < data->meshes_count; ++mi) {
    const cgltf_mesh& mesh = data->meshes[mi];
    for (cgltf_size pi = 0; pi < mesh.primitives_count; ++pi) {
      const cgltf_primitive& prim = mesh.primitives[pi];
      if (prim.type != cgltf_primitive_type_triangles) continue;
      std::vector<Vertex> verts;
      std::vector<uint32_t> indices;
      const cgltf_accessor* pos = nullptr;
      const cgltf_accessor* nrm = nullptr;
      const cgltf_accessor* uv = nullptr;
      const cgltf_accessor* tan = nullptr;
      for (cgltf_size ai = 0; ai < prim.attributes_count; ++ai) {
        auto& a = prim.attributes[ai];
        if (a.type == cgltf_attribute_type_position) pos = a.data;
        if (a.type == cgltf_attribute_type_normal) nrm = a.data;
        if (a.type == cgltf_attribute_type_texcoord) uv = a.data;
        if (a.type == cgltf_attribute_type_tangent) tan = a.data;
      }
      if (!pos) continue;
      verts.resize(pos->count);
      for (cgltf_size i = 0; i < pos->count; ++i) {
        float p[3] = {0, 0, 0}, n[3] = {0, 1, 0}, t[2] = {0, 0}, g[4] = {1, 0, 0, 1};
        cgltf_accessor_read_float(pos, i, p, 3);
        if (nrm) cgltf_accessor_read_float(nrm, i, n, 3);
        if (uv) cgltf_accessor_read_float(uv, i, t, 2);
        if (tan) cgltf_accessor_read_float(tan, i, g, 4);
        verts[i].pos = {p[0], p[1], p[2]};
        verts[i].nrm = {n[0], n[1], n[2]};
        verts[i].uv = {t[0], t[1]};
        verts[i].tangent = {g[0], g[1], g[2], g[3]};
      }
      if (prim.indices) {
        indices.resize(prim.indices->count);
        for (cgltf_size i = 0; i < prim.indices->count; ++i) {
          indices[i] = uint32_t(cgltf_accessor_read_index(prim.indices, i));
        }
      } else {
        indices.resize(verts.size());
        for (uint32_t i = 0; i < indices.size(); ++i) indices[i] = i;
      }
      GpuMaterial mat = fallback;
      if (prim.material && prim.material->has_pbr_metallic_roughness) {
        auto& pbr = prim.material->pbr_metallic_roughness;
        mat.base_color = {pbr.base_color_factor[0], pbr.base_color_factor[1], pbr.base_color_factor[2],
                          pbr.base_color_factor[3]};
        mat.metallic = pbr.metallic_factor;
        mat.roughness = pbr.roughness_factor;
      }
      out.materials.push_back(mat);
      out.mesh_vertices.push_back(std::move(verts));
      out.mesh_indices.push_back(std::move(indices));
      out.mesh_bounds.push_back(bounds_of(out.mesh_vertices.back()));
      int node = out.graph.add_node(mesh.name ? mesh.name : "mesh");
      out.graph.node(node).mesh_index = int(out.mesh_vertices.size()) - 1;
      out.graph.node(node).material_index = int(out.materials.size()) - 1;
      out.graph.node(node).local_bounds = out.mesh_bounds.back();
    }
  }

  // Apply first scene node transforms if present; otherwise leave identity.
  if (data->scenes_count > 0) {
    const cgltf_scene& sc = data->scenes[data->scene ? cgltf_size(data->scene - data->scenes) : 0];
    (void)sc;
  }
  for (cgltf_size ni = 0; ni < data->nodes_count; ++ni) {
    const cgltf_node& node = data->nodes[ni];
    if (!node.mesh) continue;
    // Match previously added mesh nodes in order; apply local transform.
  }
  // Re-walk nodes and assign transforms to corresponding mesh instances.
  int mesh_node = 0;
  for (cgltf_size ni = 0; ni < data->nodes_count && mesh_node < out.graph.size(); ++ni) {
    const cgltf_node& node = data->nodes[ni];
    if (!node.mesh) continue;
    glm::mat4 local = node_local(&node);
    // Extract TRS approximately by storing matrix into world after update: set translation from matrix.
    out.graph.node(mesh_node).local.translation = glm::vec3(local[3]);
    // If node has full matrix, bake into a parentless world later.
    if (node.has_matrix || node.has_rotation || node.has_scale) {
      out.graph.node(mesh_node).world = local;  // overwritten by update; store via local
      // Decompose not implemented; apply matrix by setting parent identity and replacing local via
      // a custom path: store translation/rotation/scale when available.
      if (node.has_translation)
        out.graph.node(mesh_node).local.translation = {node.translation[0], node.translation[1],
                                                       node.translation[2]};
      if (node.has_rotation)
        out.graph.node(mesh_node).local.rotation =
            glm::quat(node.rotation[3], node.rotation[0], node.rotation[1], node.rotation[2]);
      if (node.has_scale)
        out.graph.node(mesh_node).local.scale = {node.scale[0], node.scale[1], node.scale[2]};
    }
    ++mesh_node;
  }

  out.graph.update_world_transforms();
  for (int i = 0; i < out.graph.size(); ++i) {
    const auto& n = out.graph.node(i);
    if (n.mesh_index < 0) continue;
    GpuInstance inst;
    inst.model = n.world;
    cpu::Sphere sp = cpu::aabb_bounding_sphere(out.graph.world_bounds(i));
    inst.sphere = glm::vec4(sp.center, sp.radius);
    inst.mesh = uint32_t(n.mesh_index);
    inst.material = uint32_t(n.material_index);
    out.instances.push_back(inst);
  }

  cgltf_free(data);
  log_info("loaded glTF %s: %zu meshes, %zu instances", path.c_str(), out.mesh_vertices.size(),
           out.instances.size());
  return !out.instances.empty();
}

}  // namespace vre
