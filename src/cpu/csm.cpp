#include "cpu/csm.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

namespace vre::cpu {

std::vector<CascadeSplit> cascade_splits(float near_plane, float far_plane, int cascade_count,
                                         float lambda) {
  std::vector<CascadeSplit> out(static_cast<size_t>(cascade_count));
  float clip = far_plane - near_plane;
  float ratio = far_plane / near_plane;
  for (int i = 0; i < cascade_count; ++i) {
    float p = float(i + 1) / float(cascade_count);
    float log_split = near_plane * std::pow(ratio, p);
    float uni_split = near_plane + clip * p;
    float d = lambda * (log_split - uni_split) + uni_split;
    out[static_cast<size_t>(i)].near_plane = (i == 0) ? near_plane : out[static_cast<size_t>(i - 1)].far_plane;
    out[static_cast<size_t>(i)].far_plane = d;
  }
  out.back().far_plane = far_plane;
  return out;
}

glm::mat4 cascade_view_proj(const glm::mat4& camera_view, float fov_y_rad, float aspect,
                            float slice_near, float slice_far, glm::vec3 light_dir, float z_padding) {
  glm::mat4 inv_view = glm::inverse(camera_view);
  float tan_half = std::tan(fov_y_rad * 0.5f);
  float yn = slice_near * tan_half;
  float xn = yn * aspect;
  float yf = slice_far * tan_half;
  float xf = yf * aspect;

  glm::vec3 corners_vs[8] = {
      {-xn, -yn, -slice_near}, {xn, -yn, -slice_near}, {-xn, yn, -slice_near}, {xn, yn, -slice_near},
      {-xf, -yf, -slice_far},  {xf, -yf, -slice_far},  {-xf, yf, -slice_far},  {xf, yf, -slice_far},
  };

  glm::vec3 center(0.0f);
  glm::vec3 corners_ws[8];
  for (int i = 0; i < 8; ++i) {
    corners_ws[i] = glm::vec3(inv_view * glm::vec4(corners_vs[i], 1.0f));
    center += corners_ws[i];
  }
  center /= 8.0f;

  glm::vec3 dir = glm::normalize(light_dir);
  glm::vec3 up = std::abs(dir.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
  glm::mat4 light_view = glm::lookAt(center - dir * z_padding, center, up);

  glm::vec3 min_ls(1e30f), max_ls(-1e30f);
  for (int i = 0; i < 8; ++i) {
    glm::vec3 ls = glm::vec3(light_view * glm::vec4(corners_ws[i], 1.0f));
    min_ls = glm::min(min_ls, ls);
    max_ls = glm::max(max_ls, ls);
  }
  min_ls.z -= z_padding;
  max_ls.z += z_padding;

  glm::mat4 light_proj = glm::ortho(min_ls.x, max_ls.x, min_ls.y, max_ls.y, -max_ls.z, -min_ls.z);
  light_proj[1][1] *= -1.0f;  // Vulkan Y
  return light_proj * light_view;
}

}  // namespace vre::cpu
