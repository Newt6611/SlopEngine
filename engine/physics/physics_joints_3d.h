#pragma once

#include <flecs.h>
#include <unordered_map>

namespace JPH {
class TwoBodyConstraint;
}

namespace slop {

// Jolt owns each constraint until RemoveConstraint. One joint per child body.
class PhysicsJoints3D {
public:
    static void Register(flecs::world& ecs);
    void BeforeDestroyBody(flecs::entity body);

private:
    void Remove(flecs::entity owner);
    std::unordered_map<flecs::entity_t, JPH::TwoBodyConstraint*> active_;
};

} // namespace slop
