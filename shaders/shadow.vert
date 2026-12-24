#version 460
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 inPos;
layout(push_constant) uniform PC { uint cascade; } pc;

void main() {
  GpuInstance inst = uInst.instances[gl_InstanceIndex];
  vec4 world = inst.model * vec4(inPos, 1.0);
  gl_Position = uFrame.frame.light_vp[pc.cascade] * world;
}
