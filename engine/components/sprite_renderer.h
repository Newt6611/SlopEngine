#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <optional>

namespace slop {

struct Sprite;

struct SpriteRenderer {
    float PixelsPerUnit = 16.0f;
    // An explicit local size overrides the sprite's pixel-based dimensions.
    std::optional<glm::vec2> Size;
    glm::vec4 Color{1.0f};
    // The owner keeps the sprite alive. A null sprite draws a solid quad.
    const slop::Sprite* Sprite = nullptr;
};

} // namespace slop
