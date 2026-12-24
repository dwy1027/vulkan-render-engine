#pragma once

#include <glm/glm.hpp>

namespace vre::cpu {

// Cook-Torrance GGX metallic-roughness BRDF, matching the GPU shader.
// All directions are unit length and point away from the surface.

float saturate(float x);
float distribution_ggx(float n_dot_h, float roughness);
float geometry_schlick_ggx(float n_dot_x, float roughness);
float geometry_smith(float n_dot_v, float n_dot_l, float roughness);
glm::vec3 fresnel_schlick(float cos_theta, glm::vec3 f0);
glm::vec3 fresnel_schlick_roughness(float cos_theta, glm::vec3 f0, float roughness);

// Direct lighting contribution (not multiplied by NdotL; caller does that).
glm::vec3 eval_brdf(glm::vec3 n, glm::vec3 v, glm::vec3 l, glm::vec3 albedo, float metallic,
                    float roughness);

// Split-sum IBL: sample prefiltered env * (F * brdf.x + brdf.y) plus Lambert diffuse.
glm::vec3 eval_ibl(glm::vec3 n, glm::vec3 v, glm::vec3 albedo, float metallic, float roughness,
                   glm::vec3 irradiance, glm::vec3 prefiltered, glm::vec2 brdf_lut);

// Environment BRDF LUT integration (CPU reference for the compute shader).
glm::vec2 integrate_brdf(float n_dot_v, float roughness, int samples = 1024);

}  // namespace vre::cpu
