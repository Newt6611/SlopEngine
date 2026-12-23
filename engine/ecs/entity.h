#pragma once

#include "engine/core/logger.h"

#include <entt/entity/handle.hpp>
#include <entt/entity/registry.hpp>

#include <utility>

namespace slop {

// Copies refer to the same entity. The owning World must outlive every use of this handle.
class Entity {
public:
    [[nodiscard]] bool IsValid() const;

    template <typename T, typename... Args> decltype(auto) AddComponent(Args&&... args) {
        if (!IsValid()) {
            log::Fatal("Cannot add a component to a destroyed entity");
        }
        if (handle_.all_of<T>()) {
            log::Fatal("Entity already has this component");
        }
        return handle_.emplace<T>(std::forward<Args>(args)...);
    }

    template <typename T> [[nodiscard]] bool HasComponent() const {
        return IsValid() && handle_.all_of<T>();
    }

    template <typename T> [[nodiscard]] decltype(auto) GetComponent() {
        if (!HasComponent<T>()) {
            log::Fatal("Entity does not have the requested component");
        }
        return handle_.get<T>();
    }

    template <typename T> [[nodiscard]] decltype(auto) GetComponent() const {
        if (!HasComponent<T>()) {
            log::Fatal("Entity does not have the requested component");
        }
        return handle_.get<const T>();
    }

    template <typename T> bool RemoveComponent() {
        return HasComponent<T>() && handle_.remove<T>() != 0;
    }

private:
    friend class World;

    explicit Entity(entt::handle handle);

    entt::handle handle_;
};

} // namespace slop
