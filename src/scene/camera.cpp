#include "scene/camera.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace vre {

glm::vec3 Camera::front() const {
  float y = glm::radians(yaw);
  float p = glm::radians(pitch);
  glm::vec3 f;
  f.x = std::cos(y) * std::cos(p);
  f.y = std::sin(p);
  f.z = std::sin(y) * std::cos(p);
  return glm::normalize(f);
}

glm::vec3 Camera::right() const { return glm::normalize(glm::cross(front(), glm::vec3(0, 1, 0))); }

glm::vec3 Camera::up() const { return glm::normalize(glm::cross(right(), front())); }

glm::mat4 Camera::view() const { return glm::lookAt(position, position + front(), glm::vec3(0, 1, 0)); }

glm::mat4 Camera::proj() const {
  glm::mat4 p = glm::perspective(glm::radians(fov_y_deg), aspect, near_plane, far_plane);
  p[1][1] *= -1.0f;
  return p;
}

glm::mat4 Camera::view_proj() const { return proj() * view(); }

void Camera::look_at(glm::vec3 eye, glm::vec3 target) {
  position = eye;
  glm::vec3 d = glm::normalize(target - eye);
  pitch = glm::degrees(std::asin(std::clamp(d.y, -1.0f, 1.0f)));
  yaw = glm::degrees(std::atan2(d.z, d.x));
}

void Camera::add_yaw_pitch(float dyaw, float dpitch) {
  yaw += dyaw;
  pitch = std::clamp(pitch + dpitch, -89.0f, 89.0f);
}

void Camera::move_local(glm::vec3 delta) {
  position += right() * delta.x + glm::vec3(0, 1, 0) * delta.y + front() * delta.z;
}

}  // namespace vre
