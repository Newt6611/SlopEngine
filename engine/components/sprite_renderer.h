#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace slop {

class Texture;

struct SpriteRenderer {
    glm::vec2 Size{1.0f};
    glm::vec4 Color{1.0f};
    const slop::Texture* Texture = nullptr;
    glm::vec2 UVMin{0.0f};
    glm::vec2 UVMax{1.0f};
};

} // namespace slop
