#include "engine/physics/raycast_2d.h"

#include "engine/physics/physics_body_2d.h"
#include "engine/physics/physics_world_2d.h"

#include <glm/geometric.hpp>

#include <cmath>

namespace slop {

namespace {

std::optional<RaycastHit2D> ClosestHit(const flecs::world& world, glm::vec2 delta,
                                       const b2RayResult& hit) {
    if (!hit.hit)
        return std::nullopt;

    return RaycastHit2D{ShapeOwner(world, hit.shapeId),
                        {hit.point.x, hit.point.y},
                        {hit.normal.x, hit.normal.y},
                        hit.fraction * glm::length(delta)};
}

float CollectClosest(b2ShapeId shape, b2Pos point, b2Vec2 normal, float fraction, void* context) {
    // Match CastRayClosest: ignore initial overlaps and clip later tests to this hit.
    if (fraction == 0.f)
        return -1.f;
    auto& result = *static_cast<b2RayResult*>(context);
    result.shapeId = shape;
    result.point = point;
    result.normal = normal;
    result.fraction = fraction;
    result.hit = true;
    return fraction;
}

std::optional<RaycastHit2D> CastShape(const flecs::world& world, glm::vec2 from, glm::vec2 to,
                                      const b2ShapeProxy& shape, CollisionFilter2D filter) {
    const auto* physics = world.try_get<PhysicsWorld2D>();
    if (!physics || from == to)
        return std::nullopt;

    const auto delta = to - from;
    b2RayResult hit{};
    b2World_CastShape(physics->GetId(), {from.x, from.y}, &shape, {delta.x, delta.y},
                      {filter.Category, filter.Mask}, CollectClosest, &hit);
    return ClosestHit(world, delta, hit);
}

} // namespace

std::optional<RaycastHit2D> Raycast2D(const flecs::world& world, glm::vec2 from, glm::vec2 to,
                                      CollisionFilter2D filter) {
    const auto* physics = world.try_get<PhysicsWorld2D>();
    if (!physics || from == to)
        return std::nullopt;

    const auto delta = to - from;
    const auto hit = b2World_CastRayClosest(physics->GetId(), {from.x, from.y}, {delta.x, delta.y},
                                            {filter.Category, filter.Mask});
    return ClosestHit(world, delta, hit);
}

std::optional<RaycastHit2D> CircleCast2D(const flecs::world& world, glm::vec2 from, glm::vec2 to,
                                         float radius, CollisionFilter2D filter) {
    if (!(radius > 0) || !std::isfinite(radius))
        return std::nullopt;
    const b2Vec2 center{};
    return CastShape(world, from, to, b2MakeProxy(&center, 1, radius), filter);
}

std::optional<RaycastHit2D> BoxCast2D(const flecs::world& world, glm::vec2 from, glm::vec2 to,
                                      glm::vec2 size, CollisionFilter2D filter) {
    const auto half = size * .5f;
    if (!(half.x > 0 && half.y > 0) || !std::isfinite(half.x) || !std::isfinite(half.y))
        return std::nullopt;
    const auto box = b2MakeBox(half.x, half.y);
    return CastShape(world, from, to, b2MakeProxy(box.vertices, box.count, 0), filter);
}

} // namespace slop
