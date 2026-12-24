#ifndef VRE_COMMON_GLSL
#define VRE_COMMON_GLSL

const float PI = 3.14159265359;

struct GpuInstance {
  mat4 model;
  vec4 sphere;
  uint mesh;
  uint material;
  uint flags;
  uint pad;
};

struct GpuMaterial {
  vec4 base_color;
  float metallic;
  float roughness;
  float ao;
  float pad;
  uint albedo;
  uint metallic_roughness;
  uint normal;
  uint occlusion;
};

struct GpuMeshInfo {
  uint index_count;
  uint first_index;
  int vertex_offset;
  uint pad;
};

struct GpuFrame {
  mat4 view;
  mat4 proj;
  mat4 view_proj;
  mat4 inv_view_proj;
  mat4 light_vp[4];
  vec4 cascade_splits;
  vec4 camera_pos;
  vec4 light_dir;
  vec4 light_color;
  uvec4 env_ids;
  uint shadow_id;
  uint flags;
  float exposure;
  float ibl_intensity;
  vec2 screen;
  uint instance_count;
  uint cascade_count;
};

layout(set = 0, binding = 0) uniform texture2D uTextures[];
layout(set = 0, binding = 1) uniform sampler uSampler;
layout(set = 0, binding = 2, std430) readonly buffer InstanceBuf { GpuInstance instances[]; } uInstArr[];
layout(set = 0, binding = 2, std430) readonly buffer MaterialBuf { GpuMaterial materials[]; } uMatArr[];
layout(set = 0, binding = 2, std430) readonly buffer FrameBuf { GpuFrame frame; } uFrameArr[];
layout(set = 0, binding = 2, std430) buffer DrawBuf {
  uint draw_count;
  uint pad0;
  uint pad1;
  uint pad2;
  uint raw[];
} uDrawArr[];
layout(set = 0, binding = 2, std430) readonly buffer MeshBuf { GpuMeshInfo meshes[]; } uMeshArr[];
layout(set = 0, binding = 3) uniform samplerShadow uShadowSampler;

#define uInst uInstArr[0]
#define uMat uMatArr[1]
#define uFrame uFrameArr[2]
#define uDraw uDrawArr[3]
#define uMesh uMeshArr[4]

vec4 sampleTex(uint id, vec2 uv) {
  return texture(sampler2D(uTextures[nonuniformEXT(id)], uSampler), uv);
}

float saturate(float x) { return clamp(x, 0.0, 1.0); }

float distributionGGX(float NdotH, float roughness) {
  float a = roughness * roughness;
  float a2 = a * a;
  float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
  return a2 / max(PI * d * d, 1e-7);
}

float geometrySchlickGGX(float NdotX, float roughness) {
  float r = roughness + 1.0;
  float k = (r * r) / 8.0;
  return NdotX / max(NdotX * (1.0 - k) + k, 1e-7);
}

float geometrySmith(float NdotV, float NdotL, float roughness) {
  return geometrySchlickGGX(NdotV, roughness) * geometrySchlickGGX(NdotL, roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
  return F0 + (1.0 - F0) * pow(1.0 - saturate(cosTheta), 5.0);
}

vec3 fresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
  return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(1.0 - saturate(cosTheta), 5.0);
}

vec3 evalBrdf(vec3 N, vec3 V, vec3 L, vec3 albedo, float metallic, float roughness) {
  vec3 H = normalize(V + L);
  float NdotV = max(dot(N, V), 1e-4);
  float NdotL = max(dot(N, L), 0.0);
  float NdotH = max(dot(N, H), 0.0);
  float HdotV = max(dot(H, V), 0.0);
  if (NdotL <= 0.0) return vec3(0.0);
  roughness = clamp(roughness, 0.04, 1.0);
  vec3 F0 = mix(vec3(0.04), albedo, metallic);
  float D = distributionGGX(NdotH, roughness);
  float G = geometrySmith(NdotV, NdotL, roughness);
  vec3 F = fresnelSchlick(HdotV, F0);
  vec3 spec = (D * G * F) / max(4.0 * NdotV * NdotL, 1e-4);
  vec3 kd = (1.0 - F) * (1.0 - metallic);
  vec3 diff = kd * albedo / PI;
  return diff + spec;
}

#endif
