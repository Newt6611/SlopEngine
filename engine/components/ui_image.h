#pragma once

#include <glm/vec4.hpp>

namespace slop {

struct Sprite;

struct UIImage {
    // The owner keeps the sprite alive. A null sprite fills the control with Color.
    const slop::Sprite* Sprite = nullptr;
    glm::vec4 Color{1.0f};
};

} // namespace slop
