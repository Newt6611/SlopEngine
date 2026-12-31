#include "engine/physics/raycast_3d.h"

#include "engine/physics/physics_body_3d.h"
#include "engine/physics/physics_world_3d.h"

#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <glm/geometric.hpp>

#include <cmath>

namespace slop {
namespace {

class CastFilter final : public JPH::BodyFilter {
public:
    explicit CastFilter(CollisionFilter3D filter) : filter_(filter) {}

    bool ShouldCollideLocked(const JPH::Body& body) const override {
        return GroupFilter3D::Matches(filter_, body.GetCollisionGroup());
    }

private:
    CollisionFilter3D filter_;
};

class SweepCollector final : public JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> {
public:
    void AddHit(const JPH::ShapeCastResult& hit) override {
        // Reject initial overlaps before they can hide a later hit.
        if (hit.mFraction > 0)
            ClosestHitCollisionCollector::AddHit(hit);
    }
};

std::optional<RaycastHit3D> CastShape(const flecs::world& world, glm::vec3 from, glm::vec3 to,
                                      const JPH::Shape& shape, CollisionFilter3D filter) {
    const auto* physics = world.try_get<PhysicsWorld3D>();
    const auto delta = to - from;
    const float length = glm::length(delta);
    if (!physics || length == 0 || !std::isfinite(length))
        return std::nullopt;

    const auto& system = PhysicsBody3D::System(*physics);
    const JPH::RVec3 start{from.x, from.y, from.z};
    const JPH::RShapeCast cast{&shape, JPH::Vec3::sReplicate(1), JPH::RMat44::sTranslation(start),
                               {delta.x, delta.y, delta.z}};
    SweepCollector collector;
    system.GetNarrowPhaseQuery().CastShape(cast, {}, start, collector, {}, {}, CastFilter(filter));
    if (!collector.HadHit())
        return std::nullopt;

    const auto& hit = collector.mHit;
    const auto id = system.GetBodyInterface().GetUserData(hit.mBodyID2);
    if (!id)
        return std::nullopt;

    // Jolt reports the target's contact point relative to the supplied base offset.
    const auto point = start + hit.mContactPointOn2;
    const auto normal = -hit.mPenetrationAxis.Normalized();
    return RaycastHit3D{world.entity(id),
                        {point.GetX(), point.GetY(), point.GetZ()},
                        {normal.GetX(), normal.GetY(), normal.GetZ()},
                        length * hit.mFraction};
}

} // namespace

std::optional<RaycastHit3D> Raycast3D(const flecs::world& world, glm::vec3 from, glm::vec3 to,
                                      CollisionFilter3D filter) {
    const auto* physics = world.try_get<PhysicsWorld3D>();
    const auto delta = to - from;
    const float length = glm::length(delta);
    if (!physics || length == 0 || !std::isfinite(length))
        return std::nullopt;

    const auto& system = PhysicsBody3D::System(*physics);
    const JPH::RRayCast ray{{from.x, from.y, from.z}, {delta.x, delta.y, delta.z}};
    JPH::RayCastSettings settings;
    settings.mTreatConvexAsSolid = false;
    JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> collector;
    system.GetNarrowPhaseQuery().CastRay(ray, settings, collector, {}, {}, CastFilter(filter));
    if (!collector.HadHit())
        return std::nullopt;

    const auto& hit = collector.mHit;
    JPH::BodyLockRead lock(system.GetBodyLockInterface(), hit.mBodyID);
    if (!lock.Succeeded())
        return std::nullopt;
    const auto& body = lock.GetBody();
    const auto point = ray.GetPointOnRay(hit.mFraction);
    const auto normal = body.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, point);
    return RaycastHit3D{world.entity(body.GetUserData()),
                        {point.GetX(), point.GetY(), point.GetZ()},
                        {normal.GetX(), normal.GetY(), normal.GetZ()},
                        length * hit.mFraction};
}

std::optional<RaycastHit3D> SphereCast3D(const flecs::world& world, glm::vec3 from, glm::vec3 to,
                                         float radius, CollisionFilter3D filter) {
    if (!(radius > 0) || !std::isfinite(radius))
        return std::nullopt;
    JPH::SphereShape sphere(radius);
    sphere.SetEmbedded();
    return CastShape(world, from, to, sphere, filter);
}

std::optional<RaycastHit3D> BoxCast3D(const flecs::world& world, glm::vec3 from, glm::vec3 to,
                                      glm::vec3 size, CollisionFilter3D filter) {
    const auto half = size * .5f;
    if (!glm::all(glm::greaterThan(half, glm::vec3(0))) || glm::any(glm::isinf(half)))
        return std::nullopt;
    JPH::BoxShape box({half.x, half.y, half.z}, 0.f);
    box.SetEmbedded();
    return CastShape(world, from, to, box, filter);
}

} // namespace slop
