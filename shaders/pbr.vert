#version 460
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNrm;
layout(location = 2) in vec2 inUv;
layout(location = 3) in vec4 inTangent;

layout(location = 0) out vec3 vWorldPos;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec2 vUv;
layout(location = 3) out vec4 vTangent;
layout(location = 4) flat out uint vMaterial;

void main() {
  GpuInstance inst = uInst.instances[gl_InstanceIndex];
  vec4 world = inst.model * vec4(inPos, 1.0);
  vWorldPos = world.xyz;
  mat3 nmat = mat3(transpose(inverse(inst.model)));
  vNormal = normalize(nmat * inNrm);
  vUv = inUv;
  vTangent = vec4(normalize(nmat * inTangent.xyz), inTangent.w);
  vMaterial = inst.material;
  gl_Position = uFrame.frame.view_proj * world;
}
