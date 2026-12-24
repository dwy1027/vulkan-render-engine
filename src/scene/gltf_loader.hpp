#pragma once

#include "scene/procedural.hpp"

#include <string>

namespace vre {

// Load a glTF 2.0 file (.gltf or .glb) into a CPU scene. Returns false on failure.
bool load_gltf_scene(const std::string& path, CpuScene& out);

}  // namespace vre
