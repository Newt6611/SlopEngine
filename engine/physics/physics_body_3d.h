#pragma once

#include "engine/components/collision_filter_3d.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/PhysicsSystem.h>
#include <glm/vec3.hpp>

namespace slop {

class PhysicsWorld3D;

// Jolt calls the non-null filter first. Default colliders need no allocation.
class GroupFilter3D final : public JPH::GroupFilter {
public:
    explicit GroupFilter3D(CollisionFilter3D filter) : filter_(filter) {}

    static bool Matches(CollisionFilter3D filter, const JPH::CollisionGroup& other) {
        const auto* group = static_cast<const GroupFilter3D*>(other.GetGroupFilter());
        const auto target = group ? group->filter_ : CollisionFilter3D{};
        return (filter.Mask & target.Category) != 0 && (target.Mask & filter.Category) != 0;
    }

    bool CanCollide(const JPH::CollisionGroup&, const JPH::CollisionGroup& other) const override {
        return Matches(filter_, other);
    }

private:
    CollisionFilter3D filter_;
};

class QueryFilter3D final : public JPH::BodyFilter {
public:
    explicit QueryFilter3D(CollisionFilter3D filter) : filter_(filter) {}

    bool ShouldCollideLocked(const JPH::Body& body) const override {
        return GroupFilter3D::Matches(filter_, body.GetCollisionGroup());
    }

private:
    CollisionFilter3D filter_;
};

// Internal Jolt state. The system owns the bodies and outlives their use by Flecs.
struct PhysicsBody3D {
    static constexpr JPH::ObjectLayer Stationary = 0;
    static constexpr JPH::ObjectLayer Moving = 1;
    static JPH::PhysicsSystem& System(PhysicsWorld3D& world);
    static const JPH::PhysicsSystem& System(const PhysicsWorld3D& world);

    JPH::BodyID Body;
    glm::vec3 Scale{1.f};
    glm::vec3 LocalScale{1.f};
    bool Initializing = true;
};

} // namespace slop
