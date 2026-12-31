#pragma once

#include "engine/components/collision_filter_2d.h"

#include <flecs.h>
#include <glm/vec2.hpp>

#include <optional>

namespace slop {

struct RaycastHit2D {
    flecs::entity Entity;
    glm::vec2 Point; // Surface contact in world space.
    glm::vec2 Normal;
    float Distance; // Travel of the ray or shape center.
};

// Closest hit along a world-space segment. Shapes containing the start are skipped.
[[nodiscard]] std::optional<RaycastHit2D> Raycast2D(const flecs::world& world, glm::vec2 from,
                                                    glm::vec2 to, CollisionFilter2D filter = {});

// Sweep the center from one world-space point to another. Box size is full width and height.
[[nodiscard]] std::optional<RaycastHit2D> CircleCast2D(const flecs::world& world, glm::vec2 from,
                                                       glm::vec2 to, float radius,
                                                       CollisionFilter2D filter = {});
[[nodiscard]] std::optional<RaycastHit2D> BoxCast2D(const flecs::world& world, glm::vec2 from,
                                                    glm::vec2 to, glm::vec2 size,
                                                    CollisionFilter2D filter = {});

} // namespace slop
