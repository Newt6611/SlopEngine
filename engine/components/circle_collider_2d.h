#pragma once

#include "engine/components/collision_filter_2d.h"

#include <glm/vec2.hpp>

namespace slop {

struct CircleCollider2D {
    float Radius = .5f;
    glm::vec2 Offset{0.f};
    bool IsTrigger = false;
    CollisionFilter2D Filter{};
};

} // namespace slop
