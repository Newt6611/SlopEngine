#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <string>

namespace slop {
struct Sprite2D {
    std::string TexturePath;
    glm::vec2 Size{1, 1};
    glm::vec4 Color{1};
};

// Axis-aligned view in world units, centered on the entity.
struct Camera2D {
    glm::vec2 Size{16, 9};
};
} // namespace slop
