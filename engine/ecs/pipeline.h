#pragma once

#include "engine/ecs/phases.h"
#include <flecs.h>

#include <cstddef>
#include <exception>
#include <utility>
#include <vector>

namespace slop {

class Input;
struct InputState {
    Input& Device;
};

// Import CoreModule or a Slop feature module before the first frame.
void RunFrame(flecs::world& world, float delta_time);

namespace detail {
void ConfigurePipeline(flecs::world& ecs);
struct WorldContext {
    std::size_t NextOrder = 0;
    bool Running = false;
    std::vector<flecs::entity_t> Pending;
    std::exception_ptr Failure;
};

inline WorldContext& Context(const flecs::world& ecs) { return ecs.get_mut<WorldContext>(); }

} // namespace detail

// Let the pipeline finish safely before propagating a callback exception.
template <typename Func> void GuardCallback(flecs::iter& it, Func&& callback) {
    auto& failure = detail::Context(it.world()).Failure;
    if (!failure) {
        try {
            callback();
        } catch (...) {
            failure = std::current_exception();
        }
    }
}

namespace detail {
// A run callback owns its iterator until next() returns false.
template <typename Func> void InvokeQuery(flecs::iter& it, Func&& callback) {
    if (Context(it.world()).Failure) {
        it.fini();
        return;
    }
    GuardCallback(it, [&] {
        try {
            callback(it);
        } catch (...) {
            it.fini();
            throw;
        }
    });
}
} // namespace detail

} // namespace slop
