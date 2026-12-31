#include "engine/physics/overlap_3d.h"

#include "engine/physics/physics_body_3d.h"
#include "engine/physics/physics_world_3d.h"

#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <glm/common.hpp>
#include <glm/vector_relational.hpp>

#include <algorithm>
#include <cmath>

namespace slop {
namespace {

class OverlapCollector final : public JPH::CollideShapeCollector {
public:
    explicit OverlapCollector(const flecs::world& world) : world_(world) {}

    void OnBody(const JPH::Body& body) override { owner_ = body.GetUserData(); }

    void AddHit(const JPH::CollideShapeResult&) override {
        // A body can produce several contacts. Only its first hit matters.
        if (owner_) {
            Matches.push_back(world_.entity(owner_));
            owner_ = 0;
        }
    }

    std::vector<flecs::entity> Matches;

private:
    const flecs::world& world_;
    flecs::entity_t owner_ = 0;
};

std::vector<flecs::entity> Overlap(const flecs::world& world, glm::vec3 center,
                                   const JPH::Shape& shape, CollisionFilter3D filter) {
    const auto* physics = world.try_get<PhysicsWorld3D>();
    if (!physics || glm::any(glm::isnan(center)) || glm::any(glm::isinf(center)))
        return {};

    const auto& system = PhysicsBody3D::System(*physics);
    const JPH::RVec3 position{center.x, center.y, center.z};
    OverlapCollector collector(world);
    system.GetNarrowPhaseQuery().CollideShape(&shape, JPH::Vec3::sReplicate(1),
                                              JPH::RMat44::sTranslation(position), {}, position,
                                              collector, {}, {}, QueryFilter3D(filter));
    std::ranges::sort(collector.Matches, {}, [](const flecs::entity& e) { return e.id(); });
    return std::move(collector.Matches);
}

} // namespace

std::vector<flecs::entity> OverlapSphere3D(const flecs::world& world, glm::vec3 center,
                                           float radius, CollisionFilter3D filter) {
    if (!(radius > 0) || !std::isfinite(radius))
        return {};
    JPH::SphereShape sphere(radius);
    sphere.SetEmbedded();
    return Overlap(world, center, sphere, filter);
}

std::vector<flecs::entity> OverlapBox3D(const flecs::world& world, glm::vec3 center, glm::vec3 size,
                                        CollisionFilter3D filter) {
    const auto half = size * .5f;
    if (!glm::all(glm::greaterThan(half, glm::vec3(0))) || glm::any(glm::isinf(half)))
        return {};
    JPH::BoxShape box({half.x, half.y, half.z}, 0.f);
    box.SetEmbedded();
    return Overlap(world, center, box, filter);
}

} // namespace slop
