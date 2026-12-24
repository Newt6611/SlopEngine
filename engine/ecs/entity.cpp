#include "engine/ecs/entity.h"

#include "engine/components/transform.h"

#include <vector>

namespace slop {
namespace {

// Only Entity can edit these links, so both sides always agree.
struct Hierarchy {
    std::optional<Entity> Parent;
    std::vector<Entity> Children;
};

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

Entity::Entity(entt::handle handle) : handle_(handle) {}

bool Entity::IsValid() const { return handle_.valid(); }

Entity Entity::AddChild() {
    if (!IsValid()) {
        log::Fatal("Cannot add a child to a destroyed entity");
    }
    auto& registry = *handle_.registry();
    Entity child(entt::handle{registry, registry.create()});
    child.SetParent(*this);
    return child;
}

bool Entity::SetParent(Entity parent, ParentMode mode) {
    if (!IsValid() || !parent.IsValid() || handle_.registry() != parent.handle_.registry() ||
        parent == *this) {
        return false;
    }
    const auto previous = GetParent();
    if (previous == parent) {
        return true;
    }

    // Only a node with descendants can create a cycle by moving under one of them.
    if (!GetChildren().empty()) {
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

    parent.handle_.get_or_emplace<Hierarchy>().Children.push_back(*this);
    if (previous) {
        RemoveParent();
    }
    handle_.get_or_emplace<Hierarchy>().Parent = parent;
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

    auto& links = parent->handle_.get<Hierarchy>();
    std::erase(links.Children, *this);
    if (links.Children.empty() && !links.Parent) {
        parent->handle_.remove<Hierarchy>();
    }

    auto& self = handle_.get<Hierarchy>();
    self.Parent.reset();
    if (self.Children.empty()) {
        handle_.remove<Hierarchy>();
    }
    return true;
}

std::optional<Entity> Entity::GetParent() const {
    if (const auto* links = IsValid() ? handle_.try_get<Hierarchy>() : nullptr) {
        return links->Parent;
    }
    return std::nullopt;
}

std::span<const Entity> Entity::GetChildren() const {
    if (const auto* links = IsValid() ? handle_.try_get<Hierarchy>() : nullptr) {
        return links->Children;
    }
    return {};
}

void Entity::DetachChildren() {
    auto* parent = handle_.try_get<Hierarchy>();
    if (!parent) {
        return;
    }
    // Removing a child's component can relocate the parent's storage in EnTT.
    auto children = std::move(parent->Children);
    for (auto child : children) {
        auto& links = child.handle_.get<Hierarchy>();
        links.Parent.reset();
        if (links.Children.empty()) {
            child.handle_.remove<Hierarchy>();
        }
    }
}

} // namespace slop
