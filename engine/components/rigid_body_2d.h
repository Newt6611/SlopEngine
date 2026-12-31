#pragma once

#include <glm/vec2.hpp>

namespace slop {

enum class BodyType { STATIC, KINEMATIC, DYNAMIC };

struct RigidBody2D {
    BodyType Type = BodyType::STATIC;
    float GravityScale = 1.f;
    float LinearDamping = 0.f;
    float AngularDamping = 0.f;
};

// World-space velocity in m/s. Set it to change speed, read it after physics.
struct LinearVelocity2D {
    glm::vec2 Value{0.f};
};

// Continuous force in newtons, applied at the center of mass on every fixed step.
struct Force2D {
    glm::vec2 Value{0.f};
};

// Emit once for an instantaneous change in momentum (N·s).
struct ApplyImpulse2D {
    glm::vec2 Value{0.f};
};

} // namespace slop
