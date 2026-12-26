#pragma once

#include "engine/ecs/entity.h"
#include "engine/ecs/system.h"

#include <concepts>
#include <cstddef>
#include <exception>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

namespace slop {

namespace detail {
// Flecs runs the callback in a noexcept runner destructor. Report failures
// after it has finished the iteration and flushed its command queue.
template <typename Func> void InvokeSystem(flecs::iter& it, Func&& callback) {
    auto& failure = *it.param<std::exception_ptr>();
    if (!failure) {
        try {
            callback();
        } catch (...) {
            failure = std::current_exception();
        }
    }
}

// A run callback owns its iterator until next() returns false.
template <typename Func> void InvokeQuery(flecs::iter& it, Func&& callback) {
    InvokeSystem(it, [&] {
        try {
            callback(it);
        } catch (...) {
            it.fini();
            throw;
        }
    });
}
} // namespace detail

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

    template <typename T, typename... Args> T& AddSystem(Args&&... args) {
        auto instance = std::make_shared<T>(std::forward<Args>(args)...);
        if constexpr (std::derived_from<T, System>) {
            instance->world_ = this;
            systems_.push_back({instance, instance.get(), flecs::system{}});
        } else {
            auto handle = RegisterNative(*instance);
            systems_.push_back({instance, nullptr, handle});
        }
        return *instance;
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
    template <typename T> flecs::system RegisterNative(T& instance) {
        if constexpr (requires { instance.Register(world_); }) {
            return instance.Register(world_);
        } else {
            // UI and render extraction run once per update, even for an empty scene.
            return world_.system<>().kind(0).run([this, &instance](flecs::iter& it) {
                detail::InvokeSystem(it, [&] { instance.Update(*this); });
            });
        }
    }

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
    // Keep instances stable for callbacks and references returned by AddSystem.
    struct Registration {
        std::shared_ptr<void> Instance;
        System* Custom;
        flecs::system Native;
    };
    std::vector<Registration> systems_;
    std::size_t started_count_ = 0;
};

} // namespace slop
