#include "engine/serialization/component_registry.h"
#include "engine/modules/modules.h"

#include "engine/components/box_collider_3d.h"
#include "engine/components/capsule_collider_3d.h"
#include "engine/components/physics_material_3d.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/sphere_collider_3d.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/hierarchy.h"
#include "engine/physics/physics_body_3d.h"
#include "engine/physics/physics_joints_3d.h"
#include "engine/physics/physics_world_3d.h"
#include "engine/systems/physics_system_3d.h"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>

#include <algorithm>
#include <cmath>

namespace slop {
namespace {

JPH::EMotionType NativeType(BodyType type) {
    switch (type) {
    case BodyType::DYNAMIC:
        return JPH::EMotionType::Dynamic;
    case BodyType::KINEMATIC:
        return JPH::EMotionType::Kinematic;
    case BodyType::STATIC:
        return JPH::EMotionType::Static;
    }
    return JPH::EMotionType::Static;
}

JPH::BodyInterface& Bodies(flecs::entity entity) {
    return PhysicsBody3D::System(entity.world().get_mut<PhysicsWorld3D>()).GetBodyInterface();
}

PhysicsMaterial3D Surface(const PhysicsMaterial3D* material) {
    if (!material)
        return {};
    return {.Friction = std::isfinite(material->Friction) ? std::max(0.f, material->Friction)
                                                         : PhysicsMaterial3D{}.Friction,
            .Restitution = std::isfinite(material->Restitution)
                               ? std::clamp(material->Restitution, 0.f, 1.f)
                               : PhysicsMaterial3D{}.Restitution};
}

void DestroyBody(flecs::entity entity, PhysicsBody3D& runtime) {
    // At world shutdown Jolt releases any remaining bodies with the system.
    if (runtime.Body.IsInvalid() || ecs_is_fini(entity.world().c_ptr()))
        return;
    auto& bodies = Bodies(entity);
    entity.world().get_mut<PhysicsJoints3D>().BeforeDestroyBody(entity);
    bodies.RemoveBody(runtime.Body);
    bodies.DestroyBody(runtime.Body);
    runtime.Body = {};
}

void UpdateBody(flecs::entity entity, PhysicsBody3D& runtime, bool pose_only) {
    // Once gameplay starts, the physics phase owns pose synchronization.
    const auto scale = entity.get<Transform>().Scale;
    if (pose_only && !runtime.Initializing && runtime.LocalScale == scale)
        return;
    runtime.LocalScale = scale;
    Transform pose;
    const auto& body = entity.get<RigidBody3D>();
    if (!pose.SetLocalMatrix(CurrentWorldMatrix(entity)) ||
        (body.Type == BodyType::DYNAMIC && (!(body.Mass > 0) || !std::isfinite(body.Mass)))) {
        DestroyBody(entity, runtime);
        return;
    }

    const auto p = pose.Position;
    const auto q = pose.Rotation;
    const JPH::RVec3 position{p.x, p.y, p.z};
    const JPH::Quat rotation{q.x, q.y, q.z, q.w};
    const auto activation =
        body.Type == BodyType::STATIC ? JPH::EActivation::DontActivate : JPH::EActivation::Activate;
    if (pose_only && !runtime.Body.IsInvalid() && runtime.Scale == pose.Scale) {
        Bodies(entity).SetPositionAndRotationWhenChanged(runtime.Body, position, rotation,
                                                         activation);
        return;
    }

    DestroyBody(entity, runtime);
    JPH::RefConst<JPH::Shape> shape;
    glm::vec3 offset;
    bool trigger;
    CollisionFilter3D filter;
    if (const auto* sphere = entity.try_get<SphereCollider3D>()) {
        const auto scale = glm::abs(pose.Scale);
        const float radius = sphere->Radius * std::max({scale.x, scale.y, scale.z});
        if (!(radius > 0) || !std::isfinite(radius))
            return;
        shape = new JPH::SphereShape(radius);
        offset = sphere->Offset * pose.Scale;
        trigger = sphere->IsTrigger;
        filter = sphere->Filter;
    } else if (const auto* capsule = entity.try_get<CapsuleCollider3D>()) {
        const auto scale = glm::abs(pose.Scale);
        const float radius = capsule->Radius * std::max(scale.x, scale.z);
        const float half = .5f * capsule->CylinderHeight * scale.y;
        if (!(radius > 0 && half > 0) || !std::isfinite(half + radius))
            return;
        shape = new JPH::CapsuleShape(half, radius);
        offset = capsule->Offset * pose.Scale;
        trigger = capsule->IsTrigger;
        filter = capsule->Filter;
    } else {
        const auto& box = entity.get<BoxCollider3D>();
        const auto half = .5f * box.Size * glm::abs(pose.Scale);
        if (!glm::all(glm::greaterThan(half, glm::vec3(0))) || glm::any(glm::isinf(half)))
            return;
        shape = new JPH::BoxShape({half.x, half.y, half.z});
        offset = box.Offset * pose.Scale;
        trigger = box.IsTrigger;
        filter = box.Filter;
    }
    if (offset != glm::vec3(0))
        shape = new JPH::RotatedTranslatedShape({offset.x, offset.y, offset.z},
                                                JPH::Quat::sIdentity(), shape);

    const auto layer =
        body.Type == BodyType::STATIC ? PhysicsBody3D::Stationary : PhysicsBody3D::Moving;
    JPH::BodyCreationSettings settings(shape, position, rotation, NativeType(body.Type), layer);
    settings.mUserData = entity.id();
    settings.mIsSensor = trigger;
    if (filter != CollisionFilter3D{})
        settings.mCollisionGroup.SetGroupFilter(new GroupFilter3D(filter));
    const auto surface = Surface(entity.try_get<PhysicsMaterial3D>());
    settings.mFriction = surface.Friction;
    settings.mRestitution = surface.Restitution;
    settings.mGravityFactor = body.GravityScale;
    settings.mLinearDamping = std::max(0.f, body.LinearDamping);
    settings.mAngularDamping = std::max(0.f, body.AngularDamping);
    if (body.Type == BodyType::DYNAMIC) {
        if (body.Continuous)
            settings.mMotionQuality = JPH::EMotionQuality::LinearCast;
        settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        settings.mMassPropertiesOverride.mMass = body.Mass;
    }
    runtime.Scale = pose.Scale;
    runtime.Body = Bodies(entity).CreateAndAddBody(settings, activation);
    if (runtime.Body.IsInvalid())
        log::Error("Jolt could not allocate a body for entity {}", entity.id());
}

// A Jolt body currently takes one shape. A second collider suspends it until removed.
template <typename Collider, typename Other, typename Third> void RegisterCollider(flecs::world& ecs) {
    ecs.observer<const Transform, const RigidBody3D, const Collider, PhysicsBody3D>()
        .event(flecs::OnSet)
        .each([](flecs::iter& it, std::size_t i, const Transform&, const RigidBody3D&,
                 const Collider&, PhysicsBody3D& runtime) {
            UpdateBody(it.entity(i), runtime, it.event_id() == it.world().id<Transform>());
        });
    ecs.observer<const Transform, const RigidBody3D, const Collider>()
        .template without<Other>()
        .template without<Third>()
        .event(flecs::OnRemove)
        .each([](flecs::entity entity, const Transform&, const RigidBody3D&, const Collider&) {
            if (!ecs_is_fini(entity.world().c_ptr()))
                entity.remove<PhysicsBody3D>();
        });
    ecs.observer<const Transform, const RigidBody3D, const Collider>()
        .template without<Other>()
        .template without<Third>()
        .event(flecs::OnAdd)
        .yield_existing()
        .each([](flecs::entity entity, const Transform&, const RigidBody3D&, const Collider&) {
            entity.add<PhysicsBody3D>();
        });
}

} // namespace

Physics3DModule::Physics3DModule(flecs::world& ecs) {
    ecs.import<TransformModule>();
    ecs.emplace<PhysicsWorld3D>();
    PhysicsJoints3D::Register(ecs);
    // Scene files use the same component paths in module and preview worlds.
    ecs.scope(0, [&] { RegisterPhysics3DComponents(ecs); });
    ecs.component<CollisionEnter3D>();
    ecs.component<CollisionExit3D>();
    ecs.component<TriggerEnter3D>();
    ecs.component<TriggerExit3D>();
    ecs.component<ApplyImpulse3D>().member(&ApplyImpulse3D::Value, "Value");

    ecs.component<PhysicsBody3D>()
        .on_add([](flecs::entity entity, PhysicsBody3D& runtime) {
            UpdateBody(entity, runtime, false);
        })
        .on_remove(DestroyBody);
    RegisterCollider<BoxCollider3D, SphereCollider3D, CapsuleCollider3D>(ecs);
    RegisterCollider<SphereCollider3D, BoxCollider3D, CapsuleCollider3D>(ecs);
    RegisterCollider<CapsuleCollider3D, BoxCollider3D, SphereCollider3D>(ecs);
    // Surface edits preserve the body's pose, velocity and identity.
    ecs.observer<const PhysicsMaterial3D>()
        .event(flecs::OnAdd)
        .event(flecs::OnSet)
        .event(flecs::OnRemove)
        .each([](flecs::iter& it, std::size_t i, const PhysicsMaterial3D& material) {
            if (ecs_is_fini(it.world().c_ptr()))
                return;
            auto entity = it.entity(i);
            const auto* runtime = entity.try_get<PhysicsBody3D>();
            if (!runtime || runtime->Body.IsInvalid())
                return;
            const auto surface = Surface(it.event() == flecs::OnRemove ? nullptr : &material);
            auto& bodies = Bodies(entity);
            bodies.SetFriction(runtime->Body, surface.Friction);
            bodies.SetRestitution(runtime->Body, surface.Restitution);
        });
    ecs.observer<const PhysicsBody3D>()
        .with(flecs::Any)
        .event<ApplyImpulse3D>()
        .each([](flecs::iter& it, std::size_t i, const PhysicsBody3D& runtime) {
            if (runtime.Body.IsInvalid())
                return;
            auto& bodies = Bodies(it.entity(i));
            const auto* impulse = it.param<ApplyImpulse3D>();
            if (impulse && bodies.GetMotionType(runtime.Body) == JPH::EMotionType::Dynamic) {
                const auto v = impulse->Value;
                bodies.AddImpulse(runtime.Body, {v.x, v.y, v.z});
            }
        });
    PhysicsSystem3D::Register(ecs);
}

} // namespace slop
