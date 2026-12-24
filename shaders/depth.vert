#version 460
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 inPos;

void main() {
  GpuInstance inst = uInst.instances[gl_InstanceIndex];
  gl_Position = uFrame.frame.view_proj * inst.model * vec4(inPos, 1.0);
}
