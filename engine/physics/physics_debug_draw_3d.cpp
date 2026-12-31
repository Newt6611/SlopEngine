#include "engine/physics/physics_debug_draw_3d.h"

#include "engine/components/box_collider_3d.h"
#include "engine/components/capsule_collider_3d.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/sphere_collider_3d.h"
#include "engine/components/transform.h"
#include "engine/ecs/hierarchy.h"
#include "engine/physics/physics_body_3d.h"
#include "engine/physics/physics_world_3d.h"

#include <Jolt/Physics/Collision/TransformedShape.h>
#include <algorithm>
#include <cmath>

namespace slop {

std::optional<DebugCollider3D> GetDebugCollider3D(flecs::entity entity) {
    const auto* box = entity.try_get<BoxCollider3D>();
    const auto* sphere = entity.try_get<SphereCollider3D>();
    const auto* capsule = entity.try_get<CapsuleCollider3D>();
    const auto* body = entity.try_get<RigidBody3D>();
    if (!body || !entity.has<Transform>() || bool(box) + bool(sphere) + bool(capsule) != 1)
        return std::nullopt;

    Transform pose;
    if (auto* physics = entity.world().try_get_mut<PhysicsWorld3D>()) {
        const auto* runtime = entity.try_get<PhysicsBody3D>();
        if (!runtime || runtime->Body.IsInvalid())
            return std::nullopt;
        const auto& bodies = PhysicsBody3D::System(*physics).GetBodyInterface();
        const auto shape = bodies.GetTransformedShape(runtime->Body);
        // Jolt's center of mass already includes the rotated collider offset.
        const auto p = shape.mShapePositionCOM;
        const auto q = shape.mShapeRotation;
        const auto half = shape.mShape->GetLocalBounds().GetExtent();
        pose.Position = {p.GetX(), p.GetY(), p.GetZ()};
        pose.Rotation = {q.GetW(), q.GetX(), q.GetY(), q.GetZ()};
        pose.Scale = {half.GetX(), half.GetY(), half.GetZ()};
    } else {
        if (!pose.SetLocalMatrix(CurrentWorldMatrix(entity)) ||
            (body->Type == BodyType::DYNAMIC && (!(body->Mass > 0) || !std::isfinite(body->Mass))))
            return std::nullopt;
        const auto offset = capsule ? capsule->Offset : sphere ? sphere->Offset : box->Offset;
        pose.Position += pose.Rotation * (offset * pose.Scale);
        const auto scale = glm::abs(pose.Scale);
        if (capsule) {
            const float radius = capsule->Radius * std::max(scale.x, scale.z);
            const float half = .5f * capsule->CylinderHeight * scale.y;
            if (!(half > 0))
                return std::nullopt;
            pose.Scale = {radius, half + radius, radius};
        } else if (sphere) {
            pose.Scale = glm::vec3(sphere->Radius * std::max({scale.x, scale.y, scale.z}));
        } else {
            pose.Scale = .5f * box->Size * scale;
        }
        if (!glm::all(glm::greaterThan(pose.Scale, glm::vec3(0))) ||
            glm::any(glm::isinf(pose.Scale)))
            return std::nullopt;
    }
    if (capsule)
        return DebugCollider3D{pose.GetMatrix(), ColliderShape3D::CAPSULE, capsule->IsTrigger};
    if (sphere)
        return DebugCollider3D{pose.GetMatrix(), ColliderShape3D::SPHERE, sphere->IsTrigger};
    return DebugCollider3D{pose.GetMatrix(), ColliderShape3D::BOX, box->IsTrigger};
}

} // namespace slop
