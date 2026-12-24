#version 460
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#ifdef VRE_RAY_QUERY
#extension GL_EXT_ray_query : require
layout(set = 0, binding = 4) uniform accelerationStructureEXT uTLAS;
#endif
#include "common.glsl"

layout(location = 0) in vec3 vWorldPos;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vUv;
layout(location = 3) in vec4 vTangent;
layout(location = 4) flat in uint vMaterial;

layout(location = 0) out vec4 outHdr;

vec3 sampleEnv(uint id, vec3 dir, float lod) {
  // Equirectangular environment stored in a 2D texture.
  float phi = atan(dir.z, dir.x);
  float theta = acos(clamp(dir.y, -1.0, 1.0));
  vec2 uv = vec2(phi / (2.0 * PI) + 0.5, theta / PI);
  return textureLod(sampler2D(uTextures[nonuniformEXT(id)], uSampler), uv, lod).rgb;
}

float cascadeShadow(vec3 worldPos, vec3 N, vec3 L) {
  GpuFrame f = uFrame.frame;
  vec4 viewPos = f.view * vec4(worldPos, 1.0);
  float depth = -viewPos.z;
  int cascade = int(f.cascade_count) - 1;
  for (int i = 0; i < int(f.cascade_count); ++i) {
    if (depth < f.cascade_splits[i]) {
      cascade = i;
      break;
    }
  }
  vec4 ls = f.light_vp[cascade] * vec4(worldPos, 1.0);
  vec3 proj = ls.xyz / ls.w;
  proj.xy = proj.xy * 0.5 + 0.5;
  if (proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0 || proj.z > 1.0) {
    return 1.0;
  }
  float bias = max(0.008 * (1.0 - dot(N, L)), 0.002);
  float shadow = 0.0;
  vec2 texel = 1.0 / vec2(textureSize(sampler2DShadow(uTextures[nonuniformEXT(f.shadow_id)], uShadowSampler), 0).xy);
  // Atlas: 2x2 cascades
  vec2 cascadeOffset = vec2(float(cascade % 2), float(cascade / 2)) * 0.5;
  for (int y = -1; y <= 1; ++y) {
    for (int x = -1; x <= 1; ++x) {
      vec2 uv = cascadeOffset + proj.xy * 0.5 + vec2(x, y) * texel * 0.5;
      shadow += texture(sampler2DShadow(uTextures[nonuniformEXT(f.shadow_id)], uShadowSampler),
                        vec3(uv, proj.z - bias));
    }
  }
  return shadow / 9.0;
}

#ifdef VRE_RAY_QUERY
float rayShadow(vec3 origin, vec3 dir, float tmax) {
  rayQueryEXT rq;
  rayQueryInitializeEXT(rq, uTLAS,
                        gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT |
                            gl_RayFlagsSkipClosestHitShaderEXT,
                        0xFF, origin, 0.02, dir, tmax);
  rayQueryProceedEXT(rq);
  if (rayQueryGetIntersectionTypeEXT(rq, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
    return 0.0;
  }
  return 1.0;
}

vec3 rayReflect(vec3 origin, vec3 dir, vec3 fallback) {
  rayQueryEXT rq;
  rayQueryInitializeEXT(rq, uTLAS, gl_RayFlagsOpaqueEXT, 0xFF, origin, 0.02, dir, 100.0);
  rayQueryProceedEXT(rq);
  if (rayQueryGetIntersectionTypeEXT(rq, true) != gl_RayQueryCommittedIntersectionNoneEXT) {
    return fallback * 0.35 + vec3(0.15);
  }
  return fallback;
}
#endif

void main() {
  GpuFrame f = uFrame.frame;
  GpuMaterial m = uMat.materials[vMaterial];
  vec4 albedoS = m.base_color;
  if (m.albedo != 0xFFFFFFFFu) {
    albedoS *= sampleTex(m.albedo, vUv);
  }
  vec3 albedo = albedoS.rgb;
  float metallic = m.metallic;
  float roughness = m.roughness;
  if (m.metallic_roughness != 0xFFFFFFFFu) {
    vec4 mr = sampleTex(m.metallic_roughness, vUv);
    roughness *= mr.g;
    metallic *= mr.b;
  }
  float ao = m.ao;
  if (m.occlusion != 0xFFFFFFFFu) {
    ao *= sampleTex(m.occlusion, vUv).r;
  }

  vec3 N = normalize(vNormal);
  if (m.normal != 0xFFFFFFFFu) {
    vec3 T = normalize(vTangent.xyz);
    vec3 B = cross(N, T) * vTangent.w;
    mat3 TBN = mat3(T, B, N);
    vec3 tn = sampleTex(m.normal, vUv).xyz * 2.0 - 1.0;
    N = normalize(TBN * tn);
  }

  vec3 V = normalize(f.camera_pos.xyz - vWorldPos);
  vec3 L = normalize(-f.light_dir.xyz);
  float NdotL = max(dot(N, L), 0.0);
  float NdotV = max(dot(N, V), 1e-4);

  float shadow = cascadeShadow(vWorldPos, N, L);
#ifdef VRE_RAY_QUERY
  if ((f.flags & 1u) != 0u) {
    shadow = rayShadow(vWorldPos + N * 0.02, L, 200.0);
  }
#endif

  vec3 Lo = evalBrdf(N, V, L, albedo, metallic, roughness) * f.light_color.rgb * NdotL * shadow;

  vec3 irradiance = sampleEnv(f.env_ids.y, N, 0.0);
  vec3 R = reflect(-V, N);
  float lod = roughness * 4.0;
  vec3 prefiltered = sampleEnv(f.env_ids.z, R, lod);
#ifdef VRE_RAY_QUERY
  if ((f.flags & 2u) != 0u && roughness < 0.35) {
    prefiltered = rayReflect(vWorldPos + N * 0.02, R, prefiltered);
  }
#endif
  vec2 brdf = sampleTex(f.env_ids.w, vec2(NdotV, roughness)).rg;
  vec3 F0 = mix(vec3(0.04), albedo, metallic);
  vec3 F = fresnelSchlickRoughness(NdotV, F0, roughness);
  vec3 kd = (1.0 - F) * (1.0 - metallic);
  vec3 diffuse = kd * albedo * irradiance;
  vec3 specular = prefiltered * (F * brdf.x + brdf.y);
  vec3 ambient = (diffuse + specular) * ao * f.ibl_intensity;

  vec3 color = Lo + ambient;
  outHdr = vec4(color, albedoS.a);
}
