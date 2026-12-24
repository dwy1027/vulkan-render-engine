#pragma once

#include <glm/glm.hpp>

namespace vre {

class Camera {
 public:
  glm::vec3 position{0, 1.5f, 6};
  float yaw = -90.0f;    // degrees
  float pitch = -10.0f;  // degrees
  float fov_y_deg = 60.0f;
  float near_plane = 0.1f;
  float far_plane = 200.0f;
  float aspect = 16.0f / 9.0f;

  glm::vec3 front() const;
  glm::vec3 right() const;
  glm::vec3 up() const;
  glm::mat4 view() const;
  glm::mat4 proj() const;
  glm::mat4 view_proj() const;

  void look_at(glm::vec3 eye, glm::vec3 target);
  void add_yaw_pitch(float dyaw, float dpitch);
  void move_local(glm::vec3 delta);
};

}  // namespace vre
