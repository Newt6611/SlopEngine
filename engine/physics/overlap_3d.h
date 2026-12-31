#pragma once

#include "engine/components/collision_filter_3d.h"

#include <flecs.h>
#include <glm/vec3.hpp>

#include <vector>

namespace slop {

// Each matching entity appears once, even if multiple colliders overlap the area.
[[nodiscard]] std::vector<flecs::entity> OverlapSphere3D(const flecs::world& world,
                                                         glm::vec3 center, float radius,
                                                         CollisionFilter3D filter = {});

// The box is axis-aligned. Size is the full width, height and depth in world units.
[[nodiscard]] std::vector<flecs::entity> OverlapBox3D(const flecs::world& world, glm::vec3 center,
                                                      glm::vec3 size,
                                                      CollisionFilter3D filter = {});

} // namespace slop
