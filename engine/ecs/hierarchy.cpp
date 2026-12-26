#include "engine/ecs/hierarchy.h"

#include "engine/components/transform.h"

namespace slop {
namespace {

// Reparenting may happen before the first update or after local edits this frame.
glm::mat4 CurrentWorldMatrix(flecs::entity entity) {
    glm::mat4 result{1.0f};
    for (auto node = entity; node; node = node.parent()) {
        if (auto* transform = node.try_get<Transform>())
            result = transform->GetMatrix() * result;
    }
    return result;
}
} // namespace

flecs::entity AddChild(flecs::entity parent) {
    parent.add(flecs::OrderedChildren);
    return parent.world().entity().child_of(parent);
}

bool SetParent(flecs::entity child, flecs::entity parent, ParentMode mode) {
    if (!child.is_alive() || !parent.is_alive() ||
        child.world().get_world().c_ptr() != parent.world().get_world().c_ptr())
        return false;
    if (child.parent() == parent)
        return true;
    for (auto node = parent; node; node = node.parent()) {
        if (node == child)
            return false;
    }
    if (mode == ParentMode::KEEP_WORLD) {
        const auto parent_world = CurrentWorldMatrix(parent);
        auto* transform = child.try_get_mut<Transform>();
        if (!transform || glm::determinant(glm::mat3{parent_world}) == 0 ||
            !transform->SetLocalMatrix(glm::inverse(parent_world) * CurrentWorldMatrix(child)))
            return false;
    }
    parent.add(flecs::OrderedChildren);
    child.child_of(parent);
    return true;
}

bool RemoveParent(flecs::entity child, ParentMode mode) {
    if (!child.is_alive() || !child.parent())
        return false;
    if (mode == ParentMode::KEEP_WORLD) {
        auto* transform = child.try_get_mut<Transform>();
        if (!transform || !transform->SetLocalMatrix(CurrentWorldMatrix(child)))
            return false;
    }
    child.remove(flecs::ChildOf, flecs::Wildcard);
    return true;
}

std::vector<flecs::entity> GetChildren(flecs::entity parent) {
    std::vector<flecs::entity> children;
    if (parent.is_alive())
        parent.children([&](flecs::entity child) { children.push_back(child); });
    return children;
}

bool DestroyEntity(flecs::world& world, flecs::entity entity) {
    if (!entity.is_alive() || entity.world().get_world().c_ptr() != world.get_world().c_ptr())
        return false;
    for (auto child : GetChildren(entity))
        RemoveParent(child);
    entity.destruct();
    return true;
}
} // namespace slop
