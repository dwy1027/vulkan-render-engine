#version 460
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outLdr;
layout(push_constant) uniform PC { uint hdr_id; } pc;

vec3 aces(vec3 x) {
  const float a = 2.51;
  const float b = 0.03;
  const float c = 2.43;
  const float d = 0.59;
  const float e = 0.14;
  return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

vec3 linearToSrgb(vec3 c) {
  vec3 lo = 12.92 * c;
  vec3 hi = 1.055 * pow(max(c, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
  return mix(lo, hi, step(vec3(0.0031308), c));
}

void main() {
  vec3 hdr = texture(sampler2D(uTextures[nonuniformEXT(pc.hdr_id)], uSampler), vUv).rgb;
  vec3 mapped = linearToSrgb(aces(hdr * uFrame.frame.exposure));
  outLdr = vec4(mapped, 1.0);
}
