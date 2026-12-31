#pragma once

#include "engine/components/body_type.h"

namespace slop {

struct RigidBody3D {
    BodyType Type = BodyType::STATIC;
    float Mass = 1.f;
    float GravityScale = 1.f;
    float LinearDamping = 0.f;
    float AngularDamping = 0.f;
};

} // namespace slop
