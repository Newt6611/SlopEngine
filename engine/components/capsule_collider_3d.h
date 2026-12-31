#pragma once

#include "engine/components/collision_filter_3d.h"

#include <glm/vec3.hpp>

namespace slop {

struct CapsuleCollider3D {
    float Radius = .5f;
    float CylinderHeight = 1.f; // Local Y length between the two hemisphere centers.
    glm::vec3 Offset{0.f};
    bool IsTrigger = false;
    CollisionFilter3D Filter{};
};

} // namespace slop
