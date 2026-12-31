#include "engine/modules/modules.h"

#include "engine/components/box_collider_3d.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/hierarchy.h"
#include "engine/physics/physics_body_3d.h"
#include "engine/physics/physics_world_3d.h"
#include "engine/systems/physics_system_3d.h"

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>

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

void DestroyBody(flecs::entity entity, PhysicsBody3D& runtime) {
    // At world shutdown Jolt releases any remaining bodies with the system.
    if (runtime.Body.IsInvalid() || ecs_is_fini(entity.world().c_ptr()))
        return;
    auto& bodies = Bodies(entity);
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
    const auto& box = entity.get<BoxCollider3D>();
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
    const auto half = .5f * box.Size * glm::abs(pose.Scale);
    if (!glm::all(glm::greaterThan(half, glm::vec3(0))) || glm::any(glm::isinf(half)))
        return;
    JPH::RefConst<JPH::Shape> shape = new JPH::BoxShape({half.x, half.y, half.z});
    const auto offset = box.Offset * pose.Scale;
    if (offset != glm::vec3(0))
        shape = new JPH::RotatedTranslatedShape({offset.x, offset.y, offset.z},
                                                JPH::Quat::sIdentity(), shape);

    const auto layer =
        body.Type == BodyType::STATIC ? PhysicsBody3D::Stationary : PhysicsBody3D::Moving;
    JPH::BodyCreationSettings settings(shape, position, rotation, NativeType(body.Type), layer);
    settings.mUserData = entity.id();
    settings.mIsSensor = box.IsTrigger;
    settings.mGravityFactor = body.GravityScale;
    settings.mLinearDamping = std::max(0.f, body.LinearDamping);
    settings.mAngularDamping = std::max(0.f, body.AngularDamping);
    if (body.Type == BodyType::DYNAMIC) {
        settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
        settings.mMassPropertiesOverride.mMass = body.Mass;
    }
    runtime.Scale = pose.Scale;
    runtime.Body = Bodies(entity).CreateAndAddBody(settings, activation);
    if (runtime.Body.IsInvalid())
        log::Error("Jolt could not allocate a body for entity {}", entity.id());
}

} // namespace

Physics3DModule::Physics3DModule(flecs::world& ecs) {
    ecs.import<TransformModule>();
    ecs.emplace<PhysicsWorld3D>();
    ecs.component<RigidBody3D>()
        .member(&RigidBody3D::Type, "Type")
        .member(&RigidBody3D::Mass, "Mass")
        .member(&RigidBody3D::GravityScale, "GravityScale")
        .member(&RigidBody3D::LinearDamping, "LinearDamping")
        .member(&RigidBody3D::AngularDamping, "AngularDamping");
    ecs.component<BoxCollider3D>()
        .member(&BoxCollider3D::Size, "Size")
        .member(&BoxCollider3D::Offset, "Offset")
        .member(&BoxCollider3D::IsTrigger, "IsTrigger");

    ecs.component<PhysicsBody3D>()
        .on_add([](flecs::entity entity, PhysicsBody3D& runtime) {
            UpdateBody(entity, runtime, false);
        })
        .on_remove(DestroyBody);
    ecs.observer<const Transform, const RigidBody3D, const BoxCollider3D, PhysicsBody3D>()
        .event(flecs::OnSet)
        .each([](flecs::iter& it, std::size_t i, const Transform&, const RigidBody3D&,
                 const BoxCollider3D&, PhysicsBody3D& runtime) {
            UpdateBody(it.entity(i), runtime, it.event_id() == it.world().id<Transform>());
        });
    ecs.observer<const Transform, const RigidBody3D, const BoxCollider3D>()
        .event(flecs::OnRemove)
        .each([](flecs::entity entity, const Transform&, const RigidBody3D&, const BoxCollider3D&) {
            if (!ecs_is_fini(entity.world().c_ptr()))
                entity.remove<PhysicsBody3D>();
        });
    ecs.observer<const Transform, const RigidBody3D, const BoxCollider3D>()
        .event(flecs::OnAdd)
        .yield_existing()
        .each([](flecs::entity entity, const Transform&, const RigidBody3D&, const BoxCollider3D&) {
            entity.add<PhysicsBody3D>();
        });
    PhysicsSystem3D::Register(ecs);
}

} // namespace slop
