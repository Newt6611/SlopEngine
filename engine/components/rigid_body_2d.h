#pragma once

namespace slop {

enum class BodyType { STATIC, KINEMATIC, DYNAMIC };

struct RigidBody2D {
    BodyType Type = BodyType::STATIC;
    float GravityScale = 1.f;
    float LinearDamping = 0.f;
    float AngularDamping = 0.f;
};

} // namespace slop
