#include "engine/ecs/entity.h"

#include "engine/components/transform.h"

namespace slop {
namespace {

// Reparenting may happen before the first update or after local changes this frame.
glm::mat4 CurrentWorldMatrix(Entity entity) {
    glm::mat4 result{1.0f};
    for (std::optional<Entity> node = entity; node; node = node->GetParent()) {
        if (node->HasComponent<Transform>()) {
            result = node->GetComponent<Transform>().GetMatrix() * result;
        }
    }
    return result;
}

} // namespace

Entity::Entity(flecs::entity handle) : handle_(handle) {}

bool Entity::IsValid() const { return handle_.is_alive(); }

Entity Entity::AddChild() {
    if (!IsValid()) {
        log::Fatal("Cannot add a child to a destroyed entity");
    }
    Entity child(handle_.world().entity().add<SceneEntity>());
    child.SetParent(*this);
    return child;
}

bool Entity::SetParent(Entity parent, ParentMode mode) {
    if (!IsValid() || !parent.IsValid() ||
        handle_.world().c_ptr() != parent.handle_.world().c_ptr() || parent == *this) {
        return false;
    }
    if (GetParent() == parent) {
        return true;
    }

    // Only a node with descendants can create a cycle by moving under one of them.
    if (!ChildIds().empty()) {
        for (auto ancestor = parent.GetParent(); ancestor; ancestor = ancestor->GetParent()) {
            if (*ancestor == *this) {
                return false;
            }
        }
    }

    if (mode == ParentMode::KEEP_WORLD) {
        const auto parent_world = CurrentWorldMatrix(parent);
        if (!HasComponent<Transform>() || glm::determinant(glm::mat3{parent_world}) == 0) {
            return false;
        }
        const auto local = glm::inverse(parent_world) * CurrentWorldMatrix(*this);
        if (!GetComponent<Transform>().SetLocalMatrix(local)) {
            return false;
        }
    }

    // Set this before the first attachment so table moves preserve sibling order.
    parent.handle_.add(flecs::OrderedChildren);
    handle_.child_of(parent.handle_);
    return true;
}

bool Entity::RemoveParent(ParentMode mode) {
    auto parent = GetParent();
    if (!parent) {
        return false;
    }

    if (mode == ParentMode::KEEP_WORLD &&
        (!HasComponent<Transform>() ||
         !GetComponent<Transform>().SetLocalMatrix(CurrentWorldMatrix(*this)))) {
        return false;
    }

    handle_.remove(flecs::ChildOf, parent->handle_);
    return true;
}

std::optional<Entity> Entity::GetParent() const {
    if (IsValid()) {
        if (auto parent = handle_.parent()) {
            return Entity(parent);
        }
    }
    return std::nullopt;
}

std::span<const flecs::entity_t> Entity::ChildIds() const {
    if (!IsValid() || !handle_.has(flecs::OrderedChildren)) {
        return {};
    }
    const auto children = ecs_get_ordered_children(handle_.world().c_ptr(), handle_.id());
    return {children.ids, static_cast<std::size_t>(children.count)};
}

void Entity::DetachChildren() {
    // ChildOf cascades deletion. Detach from the back, refreshing the view after each edit.
    for (auto children = GetChildren(); !children.empty(); children = GetChildren()) {
        children.back().RemoveParent();
    }
}

} // namespace slop
