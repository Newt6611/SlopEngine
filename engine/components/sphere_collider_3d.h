#pragma once

#include "engine/components/collision_filter_3d.h"

#include <glm/vec3.hpp>

namespace slop {

struct SphereCollider3D {
    float Radius = .5f;
    glm::vec3 Offset{0.f};
    bool IsTrigger = false;
    CollisionFilter3D Filter{};
};

} // namespace slop
