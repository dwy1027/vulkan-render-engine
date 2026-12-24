#include "cpu/brdf.hpp"

#include <algorithm>
#include <cmath>

namespace vre::cpu {
namespace {
constexpr float kPi = 3.14159265358979323846f;

float radical_inverse_vdc(uint32_t bits) {
  bits = (bits << 16u) | (bits >> 16u);
  bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
  bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
  bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
  bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
  return float(bits) * 2.3283064365386963e-10f;
}

glm::vec2 hammersley(uint32_t i, uint32_t n) {
  return {float(i) / float(n), radical_inverse_vdc(i)};
}

glm::vec3 importance_sample_ggx(glm::vec2 xi, glm::vec3 n, float roughness) {
  float a = roughness * roughness;
  float phi = 2.0f * kPi * xi.x;
  float cos_theta = std::sqrt((1.0f - xi.y) / (1.0f + (a * a - 1.0f) * xi.y));
  float sin_theta = std::sqrt(std::max(0.0f, 1.0f - cos_theta * cos_theta));
  glm::vec3 h(std::cos(phi) * sin_theta, std::sin(phi) * sin_theta, cos_theta);
  glm::vec3 up = std::abs(n.z) < 0.999f ? glm::vec3(0, 0, 1) : glm::vec3(1, 0, 0);
  glm::vec3 tangent = glm::normalize(glm::cross(up, n));
  glm::vec3 bitangent = glm::cross(n, tangent);
  return glm::normalize(tangent * h.x + bitangent * h.y + n * h.z);
}
}  // namespace

float saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }

float distribution_ggx(float n_dot_h, float roughness) {
  float a = roughness * roughness;
  float a2 = a * a;
  float d = n_dot_h * n_dot_h * (a2 - 1.0f) + 1.0f;
  return a2 / std::max(kPi * d * d, 1e-7f);
}

float geometry_schlick_ggx(float n_dot_x, float roughness) {
  float r = roughness + 1.0f;
  float k = (r * r) / 8.0f;
  return n_dot_x / std::max(n_dot_x * (1.0f - k) + k, 1e-7f);
}

float geometry_smith(float n_dot_v, float n_dot_l, float roughness) {
  return geometry_schlick_ggx(n_dot_v, roughness) * geometry_schlick_ggx(n_dot_l, roughness);
}

glm::vec3 fresnel_schlick(float cos_theta, glm::vec3 f0) {
  float f = std::pow(1.0f - saturate(cos_theta), 5.0f);
  return f0 + (glm::vec3(1.0f) - f0) * f;
}

glm::vec3 fresnel_schlick_roughness(float cos_theta, glm::vec3 f0, float roughness) {
  float f = std::pow(1.0f - saturate(cos_theta), 5.0f);
  glm::vec3 fr = glm::max(glm::vec3(1.0f - roughness), f0);
  return f0 + (fr - f0) * f;
}

glm::vec3 eval_brdf(glm::vec3 n, glm::vec3 v, glm::vec3 l, glm::vec3 albedo, float metallic,
                    float roughness) {
  glm::vec3 h = glm::normalize(v + l);
  float n_dot_v = std::max(glm::dot(n, v), 1e-4f);
  float n_dot_l = std::max(glm::dot(n, l), 0.0f);
  float n_dot_h = std::max(glm::dot(n, h), 0.0f);
  float h_dot_v = std::max(glm::dot(h, v), 0.0f);
  if (n_dot_l <= 0.0f) {
    return glm::vec3(0.0f);
  }
  roughness = std::clamp(roughness, 0.04f, 1.0f);
  glm::vec3 f0 = glm::mix(glm::vec3(0.04f), albedo, metallic);
  float d = distribution_ggx(n_dot_h, roughness);
  float g = geometry_smith(n_dot_v, n_dot_l, roughness);
  glm::vec3 f = fresnel_schlick(h_dot_v, f0);
  glm::vec3 spec = (d * g * f) / std::max(4.0f * n_dot_v * n_dot_l, 1e-4f);
  glm::vec3 kd = (glm::vec3(1.0f) - f) * (1.0f - metallic);
  glm::vec3 diff = kd * albedo / kPi;
  return diff + spec;
}

glm::vec3 eval_ibl(glm::vec3 n, glm::vec3 v, glm::vec3 albedo, float metallic, float roughness,
                   glm::vec3 irradiance, glm::vec3 prefiltered, glm::vec2 brdf_lut) {
  float n_dot_v = std::max(glm::dot(n, v), 1e-4f);
  glm::vec3 f0 = glm::mix(glm::vec3(0.04f), albedo, metallic);
  glm::vec3 f = fresnel_schlick_roughness(n_dot_v, f0, roughness);
  glm::vec3 kd = (glm::vec3(1.0f) - f) * (1.0f - metallic);
  glm::vec3 diffuse = kd * albedo * irradiance;
  glm::vec3 specular = prefiltered * (f * brdf_lut.x + brdf_lut.y);
  return diffuse + specular;
}

glm::vec2 integrate_brdf(float n_dot_v, float roughness, int samples) {
  glm::vec3 v(std::sqrt(std::max(0.0f, 1.0f - n_dot_v * n_dot_v)), 0.0f, n_dot_v);
  glm::vec3 n(0.0f, 0.0f, 1.0f);
  float a = 0.0f;
  float b = 0.0f;
  for (int i = 0; i < samples; ++i) {
    glm::vec2 xi = hammersley(uint32_t(i), uint32_t(samples));
    glm::vec3 h = importance_sample_ggx(xi, n, roughness);
    glm::vec3 l = glm::normalize(2.0f * glm::dot(v, h) * h - v);
    float n_dot_l = std::max(l.z, 0.0f);
    float n_dot_h = std::max(h.z, 0.0f);
    float v_dot_h = std::max(glm::dot(v, h), 0.0f);
    if (n_dot_l > 0.0f) {
      float g = geometry_smith(n_dot_v, n_dot_l, roughness);
      float g_vis = (g * v_dot_h) / std::max(n_dot_h * n_dot_v, 1e-5f);
      float fc = std::pow(1.0f - v_dot_h, 5.0f);
      a += (1.0f - fc) * g_vis;
      b += fc * g_vis;
    }
  }
  return {a / float(samples), b / float(samples)};
}

}  // namespace vre::cpu
