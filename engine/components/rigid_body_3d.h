#pragma once

#include "engine/components/body_type.h"

#include <flecs.h>
#include <glm/vec3.hpp>

namespace slop {

struct RigidBody3D {
    BodyType Type = BodyType::STATIC;
    float Mass = 1.f;
    float GravityScale = 1.f;
    float LinearDamping = 0.f;
    float AngularDamping = 0.f;
    bool Continuous = false;
};

// World-space impulse at the center of mass, in N·s.
struct ApplyImpulse3D {
    glm::vec3 Value{0.f};
};

struct CollisionEnter3D {
    flecs::entity Other;
};

struct CollisionExit3D {
    flecs::entity Other;
};

// Sent to both entities when at least one collider is a trigger.
struct TriggerEnter3D {
    flecs::entity Other;
};

struct TriggerExit3D {
    flecs::entity Other;
};

} // namespace slop
