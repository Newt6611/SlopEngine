#pragma once

#include "engine/components/collision_filter_2d.h"

#include <flecs.h>
#include <glm/vec2.hpp>

#include <vector>

namespace slop {

// Each matching entity appears once, even if multiple colliders overlap the area.
[[nodiscard]] std::vector<flecs::entity> OverlapCircle2D(const flecs::world& world,
                                                         glm::vec2 center, float radius,
                                                         CollisionFilter2D filter = {});

// The box is axis-aligned. Size is the full width and height in world units.
[[nodiscard]] std::vector<flecs::entity> OverlapBox2D(const flecs::world& world, glm::vec2 center,
                                                      glm::vec2 size,
                                                      CollisionFilter2D filter = {});

} // namespace slop
