#include "engine/systems/physics_system_2d.h"

#include "engine/components/rigid_body_2d.h"
#include "engine/components/transform.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/phases.h"
#include "engine/physics/physics_body_2d.h"
#include "engine/physics/physics_world_2d.h"

#include <box2d/box2d.h>

#include <cmath>

namespace slop {

namespace {

template <typename Event> void EmitContact(flecs::world& world, b2ShapeId first, b2ShapeId second) {
    // Box2D can report an end event after a collider has been destroyed.
    if (!b2Shape_IsValid(first) || !b2Shape_IsValid(second))
        return;

    auto owner = [&](b2ShapeId shape) {
        const auto data = b2Body_GetUserData(b2Shape_GetBody(shape));
        return world.entity(reinterpret_cast<flecs::entity_t>(data));
    };
    flecs::entity a = owner(first);
    flecs::entity b = owner(second);
    a.emit<Event>({b});
    // A sensor visitor also reports the same overlap with the roles reversed.
    if (!b2Shape_IsSensor(second))
        b.emit<Event>({a});
}

} // namespace

void PhysicsSystem2D::Register(flecs::world& ecs) {
    // End the initial set<Transform>() window before gameplay and animation edit the pose.
    ecs.system<PhysicsBody2D>().kind<phase::BeginFrame>().each(
        [](PhysicsBody2D& runtime) { runtime.Initializing = false; });

    auto& physics = ecs.get_mut<PhysicsWorld2D>();
    ecs.system<>().kind<phase::Physics2D>().run(
        [&physics](flecs::iter& it) { physics.Prepare(it.delta_time()); });

    ecs.system<const RigidBody2D, PhysicsBody2D>().kind<phase::Physics2D>().each(
        [&physics](flecs::entity entity, const RigidBody2D& body, PhysicsBody2D& runtime) {
            runtime.Initializing = false;
            if (body.Type == BodyType::DYNAMIC)
                return;

            const auto matrix = CurrentWorldMatrix(entity);
            const b2WorldTransform target{{matrix[3].x, matrix[3].y},
                                          b2MakeRot(std::atan2(matrix[0].y, matrix[0].x))};
            if (body.Type == BodyType::KINEMATIC) {
                // Include every fixed step in this frame. A stationary target stops the body.
                if (physics.SimulationTime() > 0)
                    b2Body_SetTargetTransform(runtime.Body, target, physics.SimulationTime(), true);
                return;
            }

            const auto pose = b2Body_GetTransform(runtime.Body);
            if (pose.p.x != target.p.x || pose.p.y != target.p.y || pose.q.c != target.q.c ||
                pose.q.s != target.q.s)
                b2Body_SetTransform(runtime.Body, target.p, target.q);
        });

    const auto forces = ecs.query<const PhysicsBody2D, const Force2D>();
    ecs.system<>().kind<phase::Physics2D>().run([&physics, forces](flecs::iter& it) {
        auto world = it.world();
        for (int i = 0; i < physics.StepCount(); ++i) {
            // Box2D clears accumulated forces after each step, including catch-up steps.
            forces.each([](const PhysicsBody2D& runtime, const Force2D& force) {
                if (force.Value != glm::vec2(0.f) && b2Body_GetType(runtime.Body) == b2_dynamicBody)
                    b2Body_ApplyForceToCenter(runtime.Body, {force.Value.x, force.Value.y}, true);
            });
            physics.Step();

            // The next fixed step replaces these event arrays.
            const auto contacts = b2World_GetContactEvents(physics.GetId());
            for (int j = 0; j < contacts.beginCount; ++j) {
                const auto& contact = contacts.beginEvents[j];
                EmitContact<CollisionEnter2D>(world, contact.shapeIdA, contact.shapeIdB);
            }
            for (int j = 0; j < contacts.endCount; ++j) {
                const auto& contact = contacts.endEvents[j];
                EmitContact<CollisionExit2D>(world, contact.shapeIdA, contact.shapeIdB);
            }

            const auto sensors = b2World_GetSensorEvents(physics.GetId());
            for (int j = 0; j < sensors.beginCount; ++j) {
                const auto& hit = sensors.beginEvents[j];
                EmitContact<TriggerEnter2D>(world, hit.sensorShapeId, hit.visitorShapeId);
            }
            for (int j = 0; j < sensors.endCount; ++j) {
                const auto& hit = sensors.endEvents[j];
                EmitContact<TriggerExit2D>(world, hit.sensorShapeId, hit.visitorShapeId);
            }
        }
    });

    ecs.system<const PhysicsBody2D, LinearVelocity2D>().kind<phase::Physics2D>().each(
        [](const PhysicsBody2D& runtime, LinearVelocity2D& velocity) {
            const auto v = b2Body_GetLinearVelocity(runtime.Body);
            velocity.Value = {v.x, v.y};
        });

    // Box2D reports world poses. Resolve parents first and write only local XY and Z rotation.
    ecs.system<Transform, const RigidBody2D, const PhysicsBody2D, const Transform*>()
        .kind<phase::Physics2D>()
        .term_at(3)
        .cascade(flecs::ChildOf)
        .each([](flecs::entity entity, Transform& local, const RigidBody2D& body,
                 const PhysicsBody2D& runtime, const Transform* parent) {
            if (body.Type != BodyType::DYNAMIC)
                return;
            const auto pose = b2Body_GetTransform(runtime.Body);
            glm::vec2 position{pose.p.x, pose.p.y};
            glm::vec2 axis{pose.q.c, pose.q.s};
            if (parent) {
                const auto matrix = CurrentWorldMatrix(entity.parent());
                const glm::mat2 basis(matrix);
                if (std::abs(glm::determinant(basis)) < 1e-8f)
                    return;
                const auto inverse = glm::inverse(basis);
                position = inverse * (position - glm::vec2(matrix[3]));
                axis = inverse * axis;
            }
            if (local.Scale.x < 0)
                axis = -axis;
            local.Position.x = position.x;
            local.Position.y = position.y;
            local.Rotation = glm::angleAxis(std::atan2(axis.y, axis.x), glm::vec3(0, 0, 1));
        });
}

} // namespace slop
