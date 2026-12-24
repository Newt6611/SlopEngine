#pragma once

#include <glm/vec2.hpp>

namespace slop {

class Texture;

// A sprite borrows a texture and selects a region in normalized UV coordinates.
struct Sprite {
    const slop::Texture* Texture = nullptr;
    glm::vec2 UVMin{0.0f};
    glm::vec2 UVMax{1.0f};
};

} // namespace slop
