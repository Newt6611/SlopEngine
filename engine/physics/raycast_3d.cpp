#include "engine/physics/raycast_3d.h"

#include "engine/physics/physics_body_3d.h"
#include "engine/physics/physics_world_3d.h"

#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <glm/geometric.hpp>

#include <cmath>

namespace slop {
namespace {

class RayFilter final : public JPH::BodyFilter {
public:
    explicit RayFilter(CollisionFilter3D filter) : filter_(filter) {}

    bool ShouldCollideLocked(const JPH::Body& body) const override {
        return GroupFilter3D::Matches(filter_, body.GetCollisionGroup());
    }

private:
    CollisionFilter3D filter_;
};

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
    system.GetNarrowPhaseQuery().CastRay(ray, settings, collector, {}, {}, RayFilter(filter));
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

} // namespace slop
