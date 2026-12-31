#pragma once

#include <flecs.h>
#include <glm/mat4x4.hpp>
#include <optional>

namespace slop {

enum class ColliderShape3D { BOX, SPHERE, CAPSULE };

// Model maps the shape's unit bounding box [-1, 1] into world space.
struct DebugCollider3D {
    glm::mat4 Model;
    ColliderShape3D Shape;
    bool Trigger;
};

// In a simulation world only live Jolt shapes are shown.
[[nodiscard]] std::optional<DebugCollider3D> GetDebugCollider3D(flecs::entity entity);

} // namespace slop
