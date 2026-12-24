#pragma once

#include <glm/glm.hpp>

namespace vre::cpu {

// ACES fitted curve (Narkowicz 2015), matching the GPU tonemap shader.
glm::vec3 aces_fitted(glm::vec3 x);
glm::vec3 linear_to_srgb(glm::vec3 c);
glm::vec3 tonemap_aces(glm::vec3 hdr, float exposure);

// FXAA luma helper used by tests.
float luma(glm::vec3 c);

}  // namespace vre::cpu
