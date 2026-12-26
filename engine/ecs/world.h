#pragma once

#include "engine/ecs/entity.h"
#include "engine/ecs/system.h"

#include <concepts>
#include <cstddef>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

namespace slop {

class World {
public:
    World() = default;
    ~World();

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

    // Collect handles before callbacks so removing the current component cannot
    // move a row out from under an active Flecs iterator.
    template <typename... Components, typename Func> void EachEntity(Func&& callback) {
        std::vector<Entity> matches;
        auto query = world_.query_builder<>();
        query.with<Entity::SceneEntity>();
        (query.with<std::remove_const_t<Components>>(), ...);
        query.each([&](flecs::entity e) { matches.push_back(Entity(e)); });
        for (auto entity : matches) {
            if (entity.IsValid() && (entity.HasComponent<Components>() && ...)) {
                std::apply(callback, std::tuple_cat(std::make_tuple(entity),
                                                    ComponentRef<Components>(entity)...));
            }
        }
    }

    template <typename... Components, typename Func> void Each(Func&& callback) {
        Visit<Components...>(callback);
    }

    template <typename... Components, typename Func> void Each(Func&& callback) const {
        Visit<const Components...>(callback);
    }

private:
    // Slop uses empty tags as filters and omits them from callback arguments.
    template <typename T> static auto ComponentRef(Entity entity) {
        if constexpr (std::is_empty_v<T>) {
            return std::tuple<>();
        } else {
            return std::tie(entity.GetComponent<T>());
        }
    }

    template <typename... Components, typename Func> void Visit(Func& callback) const {
        if constexpr ((std::is_empty_v<Components> || ...)) {
            auto query = world_.query_builder<>();
            (query.with<std::remove_const_t<Components>>(), ...);
            query.each([&](flecs::entity e) {
                std::apply(callback, std::tuple_cat(ComponentRef<Components>(Entity(e))...));
            });
        } else {
            world_.query<Components...>().each([&](Components&... values) { callback(values...); });
        }
    }

    flecs::world world_;
    std::vector<std::unique_ptr<System>> systems_;
    std::size_t started_count_ = 0;
};

} // namespace slop
