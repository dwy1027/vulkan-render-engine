#pragma once

#include <glm/glm.hpp>
#include <vector>

namespace vre::cpu {

struct CascadeSplit {
  float near_plane = 0;
  float far_plane = 0;
};

// Practical split scheme (GPU Gems 3, Zhang et al.): blend of log and uniform.
std::vector<CascadeSplit> cascade_splits(float near_plane, float far_plane, int cascade_count,
                                         float lambda = 0.75f);

// Light-space view-projection for one cascade. camera_* define the view frustum slice.
glm::mat4 cascade_view_proj(const glm::mat4& camera_view, float fov_y_rad, float aspect,
                            float slice_near, float slice_far, glm::vec3 light_dir,
                            float z_padding = 50.0f);

}  // namespace vre::cpu
