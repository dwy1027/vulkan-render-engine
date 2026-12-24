#version 460
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;
layout(push_constant) uniform PC { uint ldr_id; } pc;

float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void main() {
  vec2 texel = 1.0 / uFrame.frame.screen;
  vec3 rgbM = texture(sampler2D(uTextures[nonuniformEXT(pc.ldr_id)], uSampler), vUv).rgb;
  vec3 rgbN = texture(sampler2D(uTextures[nonuniformEXT(pc.ldr_id)], uSampler), vUv + vec2(0.0, -texel.y)).rgb;
  vec3 rgbS = texture(sampler2D(uTextures[nonuniformEXT(pc.ldr_id)], uSampler), vUv + vec2(0.0, texel.y)).rgb;
  vec3 rgbE = texture(sampler2D(uTextures[nonuniformEXT(pc.ldr_id)], uSampler), vUv + vec2(texel.x, 0.0)).rgb;
  vec3 rgbW = texture(sampler2D(uTextures[nonuniformEXT(pc.ldr_id)], uSampler), vUv + vec2(-texel.x, 0.0)).rgb;
  float lM = luma(rgbM), lN = luma(rgbN), lS = luma(rgbS), lE = luma(rgbE), lW = luma(rgbW);
  float lMin = min(lM, min(min(lN, lS), min(lE, lW)));
  float lMax = max(lM, max(max(lN, lS), max(lE, lW)));
  float contrast = lMax - lMin;
  if (contrast < 0.05) {
    outColor = vec4(rgbM, 1.0);
    return;
  }
  vec2 dir;
  dir.x = -((lN + lS) - 2.0 * lM);
  dir.y = ((lE + lW) - 2.0 * lM);
  dir = normalize(dir + 1e-5) * texel;
  vec3 rgbA = 0.5 * (texture(sampler2D(uTextures[nonuniformEXT(pc.ldr_id)], uSampler), vUv + dir).rgb +
                     texture(sampler2D(uTextures[nonuniformEXT(pc.ldr_id)], uSampler), vUv - dir).rgb);
  outColor = vec4(rgbA, 1.0);
}
