#pragma once

#include <glm/vec2.hpp>

namespace slop {

struct BoxCollider2D {
    glm::vec2 Size{1.f};
    glm::vec2 Offset{0.f};
    bool IsTrigger = false;
};

} // namespace slop
