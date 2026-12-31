#pragma once

#include <flecs.h>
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

// Sent to both entities when a pair of solid colliders starts or stops touching.
struct CollisionEnter2D {
    flecs::entity Other;
};

struct CollisionExit2D {
    flecs::entity Other;
};

// A trigger reports overlaps without blocking movement.
struct TriggerEnter2D {
    flecs::entity Other;
};

struct TriggerExit2D {
    flecs::entity Other;
};

} // namespace slop
