#include "engine/systems/physics_system_3d.h"

#include "engine/components/rigid_body_3d.h"
#include "engine/components/transform.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/phases.h"
#include "engine/physics/physics_body_3d.h"
#include "engine/physics/physics_world_3d.h"

#include <cmath>

namespace slop {

void PhysicsSystem3D::Register(flecs::world& ecs) {
    PhysicsWorld3D::RegisterCharacters(ecs);
    auto& physics = ecs.get_mut<PhysicsWorld3D>();
    auto& bodies = PhysicsBody3D::System(physics).GetBodyInterface();

    ecs.system<PhysicsBody3D>().kind<phase::BeginFrame>().each(
        [](PhysicsBody3D& runtime) { runtime.Initializing = false; });

    ecs.system<>().kind<phase::Physics3D>().run(
        [&physics](flecs::iter& it) { physics.Prepare(it.delta_time()); });

    ecs.system<const RigidBody3D, PhysicsBody3D>().kind<phase::Physics3D>().each(
        [&physics, &bodies](flecs::entity entity, const RigidBody3D& body, PhysicsBody3D& runtime) {
            runtime.Initializing = false;
            if (runtime.Body.IsInvalid() || body.Type == BodyType::DYNAMIC)
                return;

            Transform target;
            if (!target.SetLocalMatrix(CurrentWorldMatrix(entity)))
                return;
            const auto p = target.Position;
            const auto q = target.Rotation;
            const JPH::RVec3 position{p.x, p.y, p.z};
            const JPH::Quat rotation{q.x, q.y, q.z, q.w};
            if (body.Type == BodyType::STATIC) {
                bodies.SetPositionAndRotationWhenChanged(runtime.Body, position, rotation,
                                                         JPH::EActivation::DontActivate);
            } else if (physics.SimulationTime() > 0) {
                // A single velocity must cover all fixed steps in this frame.
                bodies.MoveKinematic(runtime.Body, position, rotation, physics.SimulationTime());
            }
        });

    ecs.system<>().kind<phase::Physics3D>().run([&physics](flecs::iter& it) { physics.Simulate(it.world()); });

    // Resolve dynamic parents first. TransformSystem builds world matrices afterwards.
    ecs.system<Transform, const RigidBody3D, const PhysicsBody3D, const Transform*>()
        .kind<phase::Physics3D>()
        .term_at(3)
        .cascade(flecs::ChildOf)
        .each([&bodies](flecs::entity entity, Transform& local, const RigidBody3D& body,
                        const PhysicsBody3D& runtime, const Transform* parent) {
            if (body.Type != BodyType::DYNAMIC || runtime.Body.IsInvalid())
                return;
            JPH::RVec3 p;
            JPH::Quat q;
            bodies.GetPositionAndRotation(runtime.Body, p, q);
            Transform pose{.Position = {p.GetX(), p.GetY(), p.GetZ()},
                           .Rotation = {q.GetW(), q.GetX(), q.GetY(), q.GetZ()}};
            if (parent || runtime.Scale != local.Scale) {
                const auto matrix = parent ? CurrentWorldMatrix(entity.parent()) : glm::mat4{1};
                if (std::abs(glm::determinant(glm::mat3(matrix))) < 1e-8f ||
                    glm::any(glm::equal(local.Scale, glm::vec3(0))))
                    return;
                // Remove the authored signed scale before extracting the local rotation.
                pose.Scale = runtime.Scale / local.Scale;
                if (!pose.SetLocalMatrix(glm::inverse(matrix) * pose.GetMatrix()))
                    return;
            }
            local.Position = pose.Position;
            local.Rotation = pose.Rotation;
        });

    ecs.system<>().kind<phase::Physics3D>().run(
        [&physics](flecs::iter& it) { physics.DispatchContacts(it.world()); });
}

} // namespace slop
