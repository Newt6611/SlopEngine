#pragma once

#include "engine/components/collision_filter_2d.h"

#include <flecs.h>
#include <glm/vec2.hpp>

#include <optional>

namespace slop {

struct RaycastHit2D {
    flecs::entity Entity;
    glm::vec2 Point;
    glm::vec2 Normal;
    float Distance;
};

// Closest hit along a world-space segment. Shapes containing the start are skipped.
[[nodiscard]] std::optional<RaycastHit2D> Raycast2D(const flecs::world& world, glm::vec2 from,
                                                    glm::vec2 to, CollisionFilter2D filter = {});

} // namespace slop
