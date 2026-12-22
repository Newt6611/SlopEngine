#pragma once

#include "engine/renderer/model.h"

#include <string>

namespace slop {

// Read the default static scene, keeping shared geometry in mesh-local space.
[[nodiscard]] ModelData load_gltf_model(const std::string& path);

} // namespace slop
