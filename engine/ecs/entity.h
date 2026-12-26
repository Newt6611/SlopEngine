#pragma once

#include "engine/core/logger.h"

#include <flecs.h>

#include <optional>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

namespace slop {

enum class ParentMode { KEEP_LOCAL, KEEP_WORLD };

// Copies refer to the same entity. The owning World must outlive every use of this handle.
class Entity {
public:
    // Preserve the stage of a Flecs query handle so deferred writes stay deferred.
    explicit Entity(flecs::entity handle);
    [[nodiscard]] bool IsValid() const;
    bool operator==(const Entity& other) const {
        return handle_.world().c_ptr() == other.handle_.world().c_ptr() &&
               handle_.id() == other.handle_.id();
    }

    [[nodiscard]] Entity AddChild();
    bool SetParent(Entity parent, ParentMode mode = ParentMode::KEEP_LOCAL);
    bool RemoveParent(ParentMode mode = ParentMode::KEEP_LOCAL);
    [[nodiscard]] std::optional<Entity> GetParent() const;
    // Borrowed in attachment order. Copy handles before changing the hierarchy.
    [[nodiscard]] auto GetChildren() const {
        auto* world = handle_.world().c_ptr();
        return ChildIds() | std::views::transform([world](flecs::entity_t id) {
                   return Entity(flecs::entity(world, id));
               });
    }

    template <typename T, typename... Args> decltype(auto) AddComponent(Args&&... args) {
        if (!IsValid()) {
            log::Fatal("Cannot add a component to a destroyed entity");
        }
        if (handle_.has<T>()) {
            log::Fatal("Entity already has this component");
        }
        if constexpr (std::is_empty_v<T>) {
            handle_.add<T>();
        } else {
            handle_.emplace<T>(std::forward<Args>(args)...);
            return handle_.get_mut<T>();
        }
    }

    template <typename T> [[nodiscard]] bool HasComponent() const {
        return IsValid() && handle_.has<T>();
    }

    template <typename T> [[nodiscard]] decltype(auto) GetComponent() {
        if (!HasComponent<T>()) {
            log::Fatal("Entity does not have the requested component");
        }
        if constexpr (std::is_empty_v<T>) {
            return;
        } else if constexpr (std::is_const_v<T>) {
            return handle_.get<std::remove_const_t<T>>();
        } else {
            return handle_.get_mut<T>();
        }
    }

    template <typename T> [[nodiscard]] decltype(auto) GetComponent() const {
        if (!HasComponent<T>()) {
            log::Fatal("Entity does not have the requested component");
        }
        if constexpr (!std::is_empty_v<T>) {
            return handle_.get<std::remove_const_t<T>>();
        }
    }

    template <typename T> bool RemoveComponent() {
        if (!HasComponent<T>()) {
            return false;
        }
        handle_.remove<T>();
        return true;
    }

private:
    friend class World;
    friend class TransformSystem;

    // Flecs also stores component definitions and other internal entities.
    struct SceneEntity {};
    [[nodiscard]] std::span<const flecs::entity_t> ChildIds() const;
    void DetachChildren();

    flecs::entity handle_;
};

} // namespace slop
