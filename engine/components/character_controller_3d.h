#pragma once

#include "engine/components/collision_filter_3d.h"
#include <glm/vec2.hpp>

namespace slop {

// Upright capsule on a root Transform at the feet. Dimensions are world units
// and Height includes both caps. Use instead of RigidBody3D.
struct CharacterController3D {
    float Radius = .35f;
    float Height = 1.8f;
    CollisionFilter3D Filter{};
    glm::vec2 DesiredVelocity{0.f}; // World X/Z, metres per second.
    float JumpSpeed = 0.f;         // Upward m/s requested for the next physics step.
    bool Grounded = false;          // Updated after each physics step.
};

} // namespace slop
