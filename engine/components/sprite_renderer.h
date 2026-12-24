#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace slop {

struct Sprite;

struct SpriteRenderer {
    glm::vec2 Size{1.0f};
    glm::vec4 Color{1.0f};
    // The owner keeps the sprite alive. A null sprite draws a solid quad.
    const slop::Sprite* Sprite = nullptr;
};

} // namespace slop
