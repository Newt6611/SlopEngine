#pragma once

#include <cstdint>
#include <flecs.h>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace slop {

enum class JointType3D { FIXED, HINGE, SWING_TWIST, WORLD_ORIENTATION };

// Local to the entity origin, not the collider center. X is the hinge/twist axis,
// Y defines zero rotation. Both frames coincide at the joint's rest pose.
struct JointFrame3D {
    glm::vec3 Anchor{0.f};
    glm::quat Rotation{1.f, 0.f, 0.f, 0.f};
};

// Position motor. Target is the second body's rotation relative to the first,
// or a world rotation for WORLD_ORIENTATION. Remove the motor to go limp.
struct JointMotor3D {
    glm::quat Target{1.f, 0.f, 0.f, 0.f};
    float Stiffness = 100.f; // N m / rad
    float Damping = 10.f;    // N m s / rad
    float MaxTorque = 50.f;  // N m per axis
};

// WORLD_ORIENTATION has no connected entity and leaves translation free.
// Attach to the second rigid body. Angles are radians relative to the first body.
// Both endpoints must belong to this world. Collision filtering remains explicit.
struct Joint3D {
    flecs::entity_t Connected = 0;
    JointType3D Type = JointType3D::FIXED;
    JointFrame3D ConnectedFrame{};
    JointFrame3D LocalFrame{};
    float MinAngle = -glm::pi<float>();
    float MaxAngle = glm::pi<float>();
    float SwingHalfAngle = glm::quarter_pi<float>();
    // Zero uses the world defaults. Longer chains may need more solver iterations.
    std::uint8_t VelocitySteps = 0;
    std::uint8_t PositionSteps = 0;
};

} // namespace slop
