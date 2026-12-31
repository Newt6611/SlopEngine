#pragma once

#include <flecs.h>
#include <glm/mat4x4.hpp>
#include <optional>

namespace slop {

// Maps a unit-radius sphere or a box spanning [-1, 1] into world space.
struct DebugCollider3D {
    glm::mat4 Model;
    bool Sphere;
    bool Trigger;
};

// In a simulation world only live Jolt shapes are shown.
[[nodiscard]] std::optional<DebugCollider3D> GetDebugCollider3D(flecs::entity entity);

} // namespace slop
