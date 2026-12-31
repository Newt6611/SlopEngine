#pragma once

#include "engine/components/collision_filter_3d.h"

#include <flecs.h>
#include <glm/vec3.hpp>

#include <optional>

namespace slop {

struct RaycastHit3D {
    flecs::entity Entity;
    glm::vec3 Point;
    glm::vec3 Normal;
    float Distance; // Travel of the ray or shape center.
};

// Closest world-space hit, including triggers. Skip shapes containing the start.
[[nodiscard]] std::optional<RaycastHit3D> Raycast3D(const flecs::world& world, glm::vec3 from,
                                                    glm::vec3 to, CollisionFilter3D filter = {});

// Sweep the center along the segment, skipping initial overlaps.
// The axis-aligned box takes full width, height and depth.
[[nodiscard]] std::optional<RaycastHit3D> SphereCast3D(const flecs::world& world, glm::vec3 from,
                                                       glm::vec3 to, float radius,
                                                       CollisionFilter3D filter = {});
[[nodiscard]] std::optional<RaycastHit3D> BoxCast3D(const flecs::world& world, glm::vec3 from,
                                                    glm::vec3 to, glm::vec3 size,
                                                    CollisionFilter3D filter = {});

} // namespace slop
