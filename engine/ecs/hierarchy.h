#pragma once

#include <flecs.h>
#include <glm/mat4x4.hpp>

#include <vector>

namespace slop {

enum class ParentMode { KEEP_LOCAL, KEEP_WORLD };

// These operations preserve sibling order and support world-space reparenting.
[[nodiscard]] glm::mat4 CurrentWorldMatrix(flecs::entity entity);
flecs::entity AddChild(flecs::entity parent);
bool SetParent(flecs::entity child, flecs::entity parent, ParentMode mode = ParentMode::KEEP_LOCAL);
bool RemoveParent(flecs::entity child, ParentMode mode = ParentMode::KEEP_LOCAL);
[[nodiscard]] std::vector<flecs::entity> GetChildren(flecs::entity parent);
// Unlike Flecs destruct(), keep the direct children alive as roots.
bool DestroyEntity(flecs::world& world, flecs::entity entity);

} // namespace slop
