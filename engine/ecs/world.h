#pragma once

#include "engine/ecs/entity.h"
#include "engine/ecs/system.h"

#include <entt/entity/registry.hpp>

#include <concepts>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

namespace slop {

class World {
public:
    World() = default;
    ~World();

    // Entity handles keep the address of this registry.
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    World(World&&) = delete;
    World& operator=(World&&) = delete;

    [[nodiscard]] Entity AddEntity();
    bool DestroyEntity(Entity entity);

    template <std::derived_from<System> T, typename... Args> T& AddSystem(Args&&... args) {
        auto system = std::make_unique<T>(std::forward<Args>(args)...);
        auto& result = *system;
        system->world_ = this;
        systems_.push_back(std::move(system));
        return result;
    }

    void Update(float delta_time);

    // Use the entity handle when the callback needs to remove a component from the current entity.
    template <typename... Components, typename Func> void EachEntity(Func&& callback) {
        if constexpr (sizeof...(Components) == 0) {
            for (auto [id] : registry_.storage<entt::entity>().each()) {
                callback(Entity(entt::handle{registry_, id}));
            }
        } else {
            registry_.view<Components...>().each([&](entt::entity id, auto&... components) {
                callback(Entity(entt::handle{registry_, id}), components...);
            });
        }
    }

    // Only pass component references to gameplay code, keeping EnTT's ID internal.
    template <typename... Components, typename Func> void Each(Func&& callback) {
        registry_.view<Components...>().each(
            [&](entt::entity, auto&... components) { callback(components...); });
    }

    template <typename... Components, typename Func> void Each(Func&& callback) const {
        registry_.view<Components...>().each(
            [&](entt::entity, const auto&... components) { callback(components...); });
    }

private:
    entt::registry registry_;
    std::vector<std::unique_ptr<System>> systems_;
    std::size_t started_count_ = 0;
};

} // namespace slop
