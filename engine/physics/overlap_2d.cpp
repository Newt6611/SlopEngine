#include "engine/physics/overlap_2d.h"

#include "engine/physics/physics_body_2d.h"
#include "engine/physics/physics_world_2d.h"
#include "engine/physics/query_shape_2d.h"

#include <algorithm>

namespace slop {
namespace {

std::vector<flecs::entity> Overlap(const flecs::world& world, glm::vec2 center,
                                   const std::optional<b2ShapeProxy>& shape,
                                   CollisionFilter2D filter) {
    const auto* physics = world.try_get<PhysicsWorld2D>();
    if (!physics || !shape || !std::isfinite(center.x) || !std::isfinite(center.y))
        return {};

    struct Query {
        const flecs::world& World;
        std::vector<flecs::entity> Matches;
    } query{world, {}};

    b2World_OverlapShape(
        physics->GetId(), {center.x, center.y}, &*shape, {filter.Category, filter.Mask},
        [](b2ShapeId id, void* context) {
            auto& q = *static_cast<Query*>(context);
            q.Matches.push_back(ShapeOwner(q.World, id));
            return true;
        },
        &query);

    // Box2D reports shapes. Group them by owner before returning gameplay targets.
    auto& matches = query.Matches;
    std::ranges::sort(matches, {}, [](const flecs::entity& e) { return e.id(); });
    matches.erase(std::unique(matches.begin(), matches.end()), matches.end());
    return std::move(query.Matches);
}

} // namespace

std::vector<flecs::entity> OverlapCircle2D(const flecs::world& world, glm::vec2 center,
                                           float radius, CollisionFilter2D filter) {
    return Overlap(world, center, detail::CircleProxy(radius), filter);
}

std::vector<flecs::entity> OverlapBox2D(const flecs::world& world, glm::vec2 center, glm::vec2 size,
                                        CollisionFilter2D filter) {
    return Overlap(world, center, detail::BoxProxy(size), filter);
}

} // namespace slop
