#pragma once

#include <glm/glm.hpp>
#include <cstdint>

namespace vre {

struct GpuInstance {
  glm::mat4 model{1};
  glm::vec4 sphere{0};  // xyz center, w radius
  uint32_t mesh = 0;
  uint32_t material = 0;
  uint32_t flags = 0;
  uint32_t pad = 0;
};

struct GpuMaterial {
  glm::vec4 base_color{1};
  float metallic = 0;
  float roughness = 0.5f;
  float ao = 1;
  float pad = 0;
  uint32_t albedo = 0;
  uint32_t metallic_roughness = 0;
  uint32_t normal = 0;
  uint32_t occlusion = 0;
};

struct GpuMeshInfo {
  uint32_t index_count = 0;
  uint32_t first_index = 0;
  int32_t vertex_offset = 0;
  uint32_t pad = 0;
};

struct GpuFrame {
  glm::mat4 view{1};
  glm::mat4 proj{1};
  glm::mat4 view_proj{1};
  glm::mat4 inv_view_proj{1};
  glm::mat4 light_vp[4]{};
  glm::vec4 cascade_splits{0};
  glm::vec4 camera_pos{0};
  glm::vec4 light_dir{0, -1, 0, 0};
  glm::vec4 light_color{1};
  glm::uvec4 env_ids{0};  // env, irradiance, prefilter, brdf
  uint32_t shadow_id = 0;
  uint32_t flags = 0;
  float exposure = 1.0f;
  float ibl_intensity = 1.0f;
  glm::vec2 screen{1};
  uint32_t instance_count = 0;
  uint32_t cascade_count = 4;
};

struct DrawIndexedIndirect {
  uint32_t index_count = 0;
  uint32_t instance_count = 0;
  uint32_t first_index = 0;
  int32_t vertex_offset = 0;
  uint32_t first_instance = 0;
};

constexpr uint32_t kFlagRayShadows = 1u;
constexpr uint32_t kFlagRayReflections = 2u;
constexpr uint32_t kFlagFxaa = 4u;
constexpr uint32_t kMaxInstances = 4096;
constexpr uint32_t kShadowMapSize = 1024;
constexpr uint32_t kCascadeCount = 4;

}  // namespace vre
