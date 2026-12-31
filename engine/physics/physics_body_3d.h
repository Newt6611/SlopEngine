#pragma once

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsSystem.h>
#include <glm/vec3.hpp>

namespace slop {

class PhysicsWorld3D;

// Internal Jolt state. The system owns the bodies and outlives their use by Flecs.
struct PhysicsBody3D {
    static constexpr JPH::ObjectLayer Stationary = 0;
    static constexpr JPH::ObjectLayer Moving = 1;
    static JPH::PhysicsSystem& System(PhysicsWorld3D& world);

    JPH::BodyID Body;
    glm::vec3 Scale{1.f};
    glm::vec3 LocalScale{1.f};
    bool Initializing = true;
};

} // namespace slop
