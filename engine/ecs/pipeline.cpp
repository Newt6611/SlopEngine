#include "engine/ecs/pipeline.h"

#include <exception>

namespace slop {

namespace {
struct SystemOrder {
    std::size_t Index;
};

} // namespace

void detail::ConfigurePipeline(flecs::world& ecs) {
    ecs.emplace<WorldContext>();
    auto& state = Context(ecs);
    // Recycled Flecs IDs can sort later registrations before earlier ones.
    // Include systems registered directly by imported Flecs modules too.
    ecs.observer().with(flecs::System).event(flecs::OnAdd).each([&state](flecs::entity system) {
        system.set<SystemOrder>({state.NextOrder++});
        if (state.Running) {
            system.disable();
            state.Pending.push_back(system.id());
        }
    });
    auto pipeline = ecs.pipeline()
                        .with(flecs::System)
                        .with(flecs::Phase)
                        .cascade(flecs::DependsOn)
                        .without(flecs::Disabled)
                        .up(flecs::DependsOn)
                        .without(flecs::Disabled)
                        .up(flecs::ChildOf)
                        .with<SystemOrder>()
                        .order_by<SystemOrder>([](flecs::entity_t, const SystemOrder* a,
                                                  flecs::entity_t, const SystemOrder* b) {
                            return (a->Index > b->Index) - (a->Index < b->Index);
                        })
                        .build();
    ecs.set_pipeline(pipeline);
}

void RunFrame(flecs::world& world, float delta_time) {
    auto& state = detail::Context(world);
    for (auto id : state.Pending) {
        if (world.is_alive(id))
            world.entity(id).enable();
    }
    state.Pending.clear();
    state.Running = true;
    // Frame boundaries let Flecs resume a rebuilt pipeline at the right system.
    // Pass the original timestep to the pipeline even when frame_begin measures it.
    world.frame_begin(delta_time);
    world.run_pipeline(0, delta_time);
    world.frame_end();
    state.Running = false;
    if (state.Failure) {
        std::rethrow_exception(std::exchange(state.Failure, {}));
    }
}

} // namespace slop
