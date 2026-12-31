#include "engine/physics/raycast_2d.h"

#include "engine/physics/physics_body_2d.h"
#include "engine/physics/physics_world_2d.h"

#include <glm/geometric.hpp>

namespace slop {

std::optional<RaycastHit2D> Raycast2D(const flecs::world& world, glm::vec2 from, glm::vec2 to,
                                      CollisionFilter2D filter) {
    const auto* physics = world.try_get<PhysicsWorld2D>();
    if (!physics || from == to)
        return std::nullopt;

    const auto delta = to - from;
    const auto hit = b2World_CastRayClosest(physics->GetId(), {from.x, from.y}, {delta.x, delta.y},
                                            {filter.Category, filter.Mask});
    if (!hit.hit)
        return std::nullopt;

    return RaycastHit2D{ShapeOwner(world, hit.shapeId),
                        {hit.point.x, hit.point.y},
                        {hit.normal.x, hit.normal.y},
                        hit.fraction * glm::length(delta)};
}

} // namespace slop
