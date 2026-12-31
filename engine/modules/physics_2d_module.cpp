#include "engine/modules/modules.h"

#include "engine/components/box_collider_2d.h"
#include "engine/components/rigid_body_2d.h"
#include "engine/components/transform.h"
#include "engine/ecs/hierarchy.h"
#include "engine/physics/physics_body_2d.h"
#include "engine/physics/physics_world_2d.h"
#include "engine/systems/physics_system_2d.h"

#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>

namespace slop {
namespace {

b2BodyType NativeType(BodyType type) {
    switch (type) {
    case BodyType::DYNAMIC:
        return b2_dynamicBody;
    case BodyType::KINEMATIC:
        return b2_kinematicBody;
    case BodyType::STATIC:
        return b2_staticBody;
    }
    return b2_staticBody;
}

b2Rot BodyRotation(const glm::mat4& matrix) {
    return b2MakeRot(std::atan2(matrix[0].y, matrix[0].x));
}

void CreateBody(flecs::entity entity, PhysicsBody2D& runtime) {
    const auto& body = entity.get<RigidBody2D>();
    // The transform system may not have run yet when a scene is instantiated.
    const auto matrix = CurrentWorldMatrix(entity);
    runtime.LocalScale = entity.get<Transform>().Scale;
    auto def = b2DefaultBodyDef();
    def.type = NativeType(body.Type);
    def.position = {matrix[3].x, matrix[3].y};
    def.rotation = BodyRotation(matrix);
    def.gravityScale = body.GravityScale;
    def.linearDamping = std::max(0.f, body.LinearDamping);
    def.angularDamping = std::max(0.f, body.AngularDamping);
    runtime.Body = b2CreateBody(entity.world().get<PhysicsWorld2D>().GetId(), &def);
}

void RemoveBox(PhysicsBody2D& runtime) {
    if (b2Shape_IsValid(runtime.Box))
        b2DestroyShape(runtime.Box, true);
    runtime.Box = {};
}

void UpdateBox(const glm::mat4& matrix, PhysicsBody2D& runtime, const BoxCollider2D& box) {
    const glm::vec2 scale{glm::length(glm::vec2(matrix[0])), glm::length(glm::vec2(matrix[1]))};
    const auto half = .5f * box.Size * scale;
    if (!(half.x > 0 && half.y > 0)) {
        RemoveBox(runtime);
        return;
    }

    auto offset = box.Offset * scale;
    if (glm::determinant(glm::mat2(matrix)) < 0)
        offset.y = -offset.y;
    const auto polygon = b2MakeOffsetBox(half.x, half.y, {offset.x, offset.y}, b2Rot_identity);
    if (b2Shape_IsValid(runtime.Box)) {
        if (b2Shape_IsSensor(runtime.Box) == box.IsTrigger) {
            b2Shape_SetPolygon(runtime.Box, &polygon);
            b2Body_UpdateMassFromShapes(runtime.Body);
            return;
        }
        RemoveBox(runtime);
    }
    auto def = b2DefaultShapeDef();
    def.isSensor = box.IsTrigger;
    runtime.Box = b2CreatePolygonShape(runtime.Body, &def, &polygon);
}

} // namespace

Physics2DModule::Physics2DModule(flecs::world& ecs) {
    ecs.import<TransformModule>();
    ecs.emplace<PhysicsWorld2D>();
    ecs.component<RigidBody2D>()
        .member(&RigidBody2D::Type, "Type")
        .member(&RigidBody2D::GravityScale, "GravityScale")
        .member(&RigidBody2D::LinearDamping, "LinearDamping")
        .member(&RigidBody2D::AngularDamping, "AngularDamping");
    ecs.component<BoxCollider2D>()
        .member(&BoxCollider2D::Size, "Size")
        .member(&BoxCollider2D::Offset, "Offset")
        .member(&BoxCollider2D::IsTrigger, "IsTrigger");

    // Component hooks run before OnAdd observers and after OnRemove observers.
    ecs.component<PhysicsBody2D>().on_add(CreateBody).on_remove([](PhysicsBody2D& runtime) {
        if (b2Body_IsValid(runtime.Body))
            b2DestroyBody(runtime.Body);
    });
    ecs.observer<PhysicsBody2D, const BoxCollider2D>()
        .event(flecs::OnAdd)
        .event(flecs::OnSet)
        .each([](flecs::entity entity, PhysicsBody2D& runtime, const BoxCollider2D& box) {
            UpdateBox(CurrentWorldMatrix(entity), runtime, box);
        });
    ecs.observer<PhysicsBody2D, const BoxCollider2D>()
        .event(flecs::OnRemove)
        .each([](PhysicsBody2D& runtime, const BoxCollider2D&) { RemoveBox(runtime); });
    // set<Transform>() can finish assigning the initial pose after OnAdd created the body.
    ecs.observer<const Transform, PhysicsBody2D>()
        .event(flecs::OnSet)
        .each([](flecs::entity entity, const Transform& transform, PhysicsBody2D& runtime) {
            const glm::vec2 scale{transform.Scale};
            if (!runtime.Initializing && runtime.LocalScale == scale)
                return;
            const auto matrix = CurrentWorldMatrix(entity);
            if (runtime.Initializing) {
                b2Body_SetTransform(runtime.Body, {matrix[3].x, matrix[3].y}, BodyRotation(matrix));
                runtime.Initializing = false;
            }
            if (runtime.LocalScale != scale) {
                runtime.LocalScale = scale;
                if (const auto* box = entity.try_get<BoxCollider2D>())
                    UpdateBox(matrix, runtime, *box);
            }
        });
    ecs.observer<const RigidBody2D, PhysicsBody2D>()
        .event(flecs::OnSet)
        .each([](const RigidBody2D& body, PhysicsBody2D& runtime) {
            runtime.Initializing = false;
            b2Body_SetType(runtime.Body, NativeType(body.Type));
            b2Body_SetGravityScale(runtime.Body, body.GravityScale);
            b2Body_SetLinearDamping(runtime.Body, std::max(0.f, body.LinearDamping));
            b2Body_SetAngularDamping(runtime.Body, std::max(0.f, body.AngularDamping));
        });

    ecs.observer<const Transform, const RigidBody2D>()
        .event(flecs::OnRemove)
        .each([](flecs::entity entity, const Transform&, const RigidBody2D&) {
            if (!ecs_is_fini(entity.world().c_ptr()))
                entity.remove<PhysicsBody2D>();
        });
    ecs.observer<const Transform, const RigidBody2D>()
        .event(flecs::OnAdd)
        .yield_existing()
        .each([](flecs::entity entity, const Transform&, const RigidBody2D&) {
            entity.add<PhysicsBody2D>();
        });
    PhysicsSystem2D::Register(ecs);
}

} // namespace slop
