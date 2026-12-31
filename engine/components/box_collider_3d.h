#pragma once

#include <glm/vec3.hpp>

namespace slop {

struct BoxCollider3D {
    glm::vec3 Size{1.f};
    glm::vec3 Offset{0.f};
    bool IsTrigger = false;
};

} // namespace slop
