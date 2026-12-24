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
    // Normalized local coordinates from bottom left (0, 0) to top right (1, 1).
    glm::vec2 Pivot{0.5f};
    glm::vec4 Color{1.0f};
    // The owner keeps the sprite alive. A null sprite draws a solid quad.
    const slop::Sprite* Sprite = nullptr;
    int Sorting = 0;
};

} // namespace slop
