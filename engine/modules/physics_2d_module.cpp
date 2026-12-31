#include "engine/modules/modules.h"

#include "engine/components/box_collider_2d.h"
#include "engine/components/circle_collider_2d.h"
#include "engine/components/physics_material_2d.h"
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
    // Components can move between archetypes. Store the stable ID, never a component pointer.
    static_assert(sizeof(flecs::entity_t) <= sizeof(void*));
    def.userData = reinterpret_cast<void*>(entity.id());
    def.type = NativeType(body.Type);
    def.position = {matrix[3].x, matrix[3].y};
    def.rotation = BodyRotation(matrix);
    if (const auto* velocity = entity.try_get<LinearVelocity2D>();
        velocity && body.Type == BodyType::DYNAMIC)
        def.linearVelocity = {velocity->Value.x, velocity->Value.y};
    def.gravityScale = body.GravityScale;
    def.linearDamping = std::max(0.f, body.LinearDamping);
    def.angularDamping = std::max(0.f, body.AngularDamping);
    runtime.Body = b2CreateBody(entity.world().get<PhysicsWorld2D>().GetId(), &def);
}

b2SurfaceMaterial Surface(const PhysicsMaterial2D* material) {
    auto surface = b2DefaultSurfaceMaterial();
    if (material) {
        surface.friction = std::max(0.f, material->Friction);
        surface.restitution = std::clamp(material->Restitution, 0.f, 1.f);
    }
    return surface;
}

void ApplyMaterial(const PhysicsBody2D& runtime, const PhysicsMaterial2D* material) {
    const auto surface = Surface(material);
    for (auto shape : {runtime.Box, runtime.Circle}) {
        if (b2Shape_IsValid(shape))
            b2Shape_SetSurfaceMaterial(shape, &surface);
    }
}

void RemoveShape(b2ShapeId& shape) {
    if (b2Shape_IsValid(shape))
        b2DestroyShape(shape, true);
    shape = {};
}

b2Filter NativeFilter(const CollisionFilter2D& filter) {
    auto result = b2DefaultFilter();
    result.categoryBits = filter.Category;
    result.maskBits = filter.Mask;
    return result;
}

b2ShapeDef ShapeDefinition(flecs::entity entity, bool trigger, const CollisionFilter2D& filter) {
    auto def = b2DefaultShapeDef();
    def.filter = NativeFilter(filter);
    def.isSensor = trigger;
    def.enableContactEvents = !trigger;
    // Box2D requires both the sensor and its visitor to opt in.
    def.enableSensorEvents = true;
    def.material = Surface(entity.try_get<PhysicsMaterial2D>());
    return def;
}

glm::vec2 ColliderScale(const glm::mat4& matrix) {
    // BodyRotation follows the X axis, so a reflection flips the local Y offset.
    glm::vec2 scale{glm::length(glm::vec2(matrix[0])), glm::length(glm::vec2(matrix[1]))};
    if (glm::determinant(glm::mat2(matrix)) < 0)
        scale.y = -scale.y;
    return scale;
}

void UpdateBox(flecs::entity entity, PhysicsBody2D& runtime, const BoxCollider2D& box) {
    const auto scale = ColliderScale(CurrentWorldMatrix(entity));
    const auto half = .5f * box.Size * glm::abs(scale);
    if (!(half.x > 0 && half.y > 0)) {
        RemoveShape(runtime.Box);
        return;
    }
    const auto offset = box.Offset * scale;
    const auto polygon = b2MakeOffsetBox(half.x, half.y, {offset.x, offset.y}, b2Rot_identity);
    if (b2Shape_IsValid(runtime.Box) && b2Shape_IsSensor(runtime.Box) == box.IsTrigger) {
        b2Shape_SetFilter(runtime.Box, NativeFilter(box.Filter));
        b2Shape_SetPolygon(runtime.Box, &polygon);
        b2Body_UpdateMassFromShapes(runtime.Body);
        return;
    }
    RemoveShape(runtime.Box);
    const auto def = ShapeDefinition(entity, box.IsTrigger, box.Filter);
    runtime.Box = b2CreatePolygonShape(runtime.Body, &def, &polygon);
}

void UpdateCircle(flecs::entity entity, PhysicsBody2D& runtime, const CircleCollider2D& circle) {
    const auto scale = ColliderScale(CurrentWorldMatrix(entity));
    // Box2D has no ellipse. Keep a circle enclosing the scaled visual.
    const float radius = circle.Radius * std::max(scale.x, std::abs(scale.y));
    if (!(radius > 0)) {
        RemoveShape(runtime.Circle);
        return;
    }
    const auto offset = circle.Offset * scale;
    const b2Circle geometry{{offset.x, offset.y}, radius};
    if (b2Shape_IsValid(runtime.Circle) && b2Shape_IsSensor(runtime.Circle) == circle.IsTrigger) {
        b2Shape_SetFilter(runtime.Circle, NativeFilter(circle.Filter));
        b2Shape_SetCircle(runtime.Circle, &geometry);
        b2Body_UpdateMassFromShapes(runtime.Body);
        return;
    }
    RemoveShape(runtime.Circle);
    const auto def = ShapeDefinition(entity, circle.IsTrigger, circle.Filter);
    runtime.Circle = b2CreateCircleShape(runtime.Body, &def, &geometry);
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
    ecs.component<LinearVelocity2D>().member(&LinearVelocity2D::Value, "Value");
    ecs.component<Force2D>().member(&Force2D::Value, "Value");
    ecs.component<ApplyImpulse2D>().member(&ApplyImpulse2D::Value, "Value");
    ecs.component<CollisionEnter2D>();
    ecs.component<CollisionExit2D>();
    ecs.component<TriggerEnter2D>();
    ecs.component<TriggerExit2D>();
    ecs.component<CollisionFilter2D>()
        .member(&CollisionFilter2D::Category, "Category")
        .member(&CollisionFilter2D::Mask, "Mask");
    ecs.component<BoxCollider2D>()
        .member(&BoxCollider2D::Size, "Size")
        .member(&BoxCollider2D::Offset, "Offset")
        .member(&BoxCollider2D::IsTrigger, "IsTrigger")
        .member(&BoxCollider2D::Filter, "Filter");

    ecs.component<CircleCollider2D>()
        .member(&CircleCollider2D::Radius, "Radius")
        .member(&CircleCollider2D::Offset, "Offset")
        .member(&CircleCollider2D::IsTrigger, "IsTrigger")
        .member(&CircleCollider2D::Filter, "Filter");
    ecs.component<PhysicsMaterial2D>()
        .member(&PhysicsMaterial2D::Friction, "Friction")
        .member(&PhysicsMaterial2D::Restitution, "Restitution");

    // Component hooks run before OnAdd observers and after OnRemove observers.
    ecs.component<PhysicsBody2D>().on_add(CreateBody).on_remove([](PhysicsBody2D& runtime) {
        if (b2Body_IsValid(runtime.Body))
            b2DestroyBody(runtime.Body);
    });
    ecs.observer<PhysicsBody2D, const BoxCollider2D>()
        .event(flecs::OnAdd)
        .event(flecs::OnSet)
        .each(UpdateBox);
    ecs.observer<PhysicsBody2D, const BoxCollider2D>()
        .event(flecs::OnRemove)
        .each([](PhysicsBody2D& runtime, const BoxCollider2D&) { RemoveShape(runtime.Box); });
    ecs.observer<PhysicsBody2D, const CircleCollider2D>()
        .event(flecs::OnAdd)
        .event(flecs::OnSet)
        .each(UpdateCircle);
    ecs.observer<PhysicsBody2D, const CircleCollider2D>()
        .event(flecs::OnRemove)
        .each([](PhysicsBody2D& runtime, const CircleCollider2D&) { RemoveShape(runtime.Circle); });
    ecs.observer<const PhysicsBody2D, const PhysicsMaterial2D>()
        .event(flecs::OnAdd)
        .event(flecs::OnSet)
        .each([](const PhysicsBody2D& runtime, const PhysicsMaterial2D& material) {
            ApplyMaterial(runtime, &material);
        });
    ecs.observer<const PhysicsBody2D, const PhysicsMaterial2D>()
        .event(flecs::OnRemove)
        .each([](const PhysicsBody2D& runtime, const PhysicsMaterial2D&) {
            ApplyMaterial(runtime, nullptr);
        });

    // set<Transform>() can finish assigning the initial pose after OnAdd created the body.
    ecs.observer<const Transform, PhysicsBody2D>()
        .event(flecs::OnSet)
        .each([](flecs::entity entity, const Transform& transform, PhysicsBody2D& runtime) {
            const glm::vec2 scale{transform.Scale};
            if (!runtime.Initializing && runtime.LocalScale == scale)
                return;
            if (runtime.Initializing) {
                const auto matrix = CurrentWorldMatrix(entity);
                b2Body_SetTransform(runtime.Body, {matrix[3].x, matrix[3].y}, BodyRotation(matrix));
                runtime.Initializing = false;
            }
            if (runtime.LocalScale != scale) {
                runtime.LocalScale = scale;
                if (const auto* box = entity.try_get<BoxCollider2D>())
                    UpdateBox(entity, runtime, *box);
                if (const auto* circle = entity.try_get<CircleCollider2D>())
                    UpdateCircle(entity, runtime, *circle);
            }
        });
    ecs.observer<const RigidBody2D, PhysicsBody2D>()
        .event(flecs::OnSet)
        .each([](flecs::entity entity, const RigidBody2D& body, PhysicsBody2D& runtime) {
            runtime.Initializing = false;
            const auto type = NativeType(body.Type);
            if (type != b2Body_GetType(runtime.Body)) {
                b2Body_SetType(runtime.Body, type);
                if (const auto* velocity = entity.try_get<LinearVelocity2D>();
                    velocity && type == b2_dynamicBody)
                    b2Body_SetLinearVelocity(runtime.Body, {velocity->Value.x, velocity->Value.y});
            }
            b2Body_SetGravityScale(runtime.Body, body.GravityScale);
            b2Body_SetLinearDamping(runtime.Body, std::max(0.f, body.LinearDamping));
            b2Body_SetAngularDamping(runtime.Body, std::max(0.f, body.AngularDamping));
        });

    ecs.observer<const LinearVelocity2D, const PhysicsBody2D>()
        .event(flecs::OnSet)
        .each([](const LinearVelocity2D& velocity, const PhysicsBody2D& runtime) {
            if (b2Body_GetType(runtime.Body) == b2_dynamicBody)
                b2Body_SetLinearVelocity(runtime.Body, {velocity.Value.x, velocity.Value.y});
        });
    ecs.observer<const PhysicsBody2D>()
        .with(flecs::Any)
        .event<ApplyImpulse2D>()
        .each([](flecs::iter& it, std::size_t, const PhysicsBody2D& runtime) {
            const auto* impulse = it.param<ApplyImpulse2D>();
            if (impulse && b2Body_GetType(runtime.Body) == b2_dynamicBody)
                b2Body_ApplyLinearImpulseToCenter(runtime.Body,
                                                  {impulse->Value.x, impulse->Value.y}, true);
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
