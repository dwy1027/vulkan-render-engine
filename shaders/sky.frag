#version 460
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outHdr;

void main() {
  GpuFrame f = uFrame.frame;
  vec4 clip = vec4(vUv * 2.0 - 1.0, 1.0, 1.0);
  vec4 world = f.inv_view_proj * clip;
  vec3 dir = normalize(world.xyz / world.w - f.camera_pos.xyz);
  float phi = atan(dir.z, dir.x);
  float theta = acos(clamp(dir.y, -1.0, 1.0));
  vec2 uv = vec2(phi / (2.0 * PI) + 0.5, theta / PI);
  vec3 env = texture(sampler2D(uTextures[nonuniformEXT(f.env_ids.x)], uSampler), uv).rgb;
  outHdr = vec4(env, 1.0);
}
