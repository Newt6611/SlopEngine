#include "engine/ecs/world.h"

#include "engine/core/logger.h"
#include "engine/modules/modules.h"

#include <exception>

namespace slop {

namespace {
struct SystemOrder {
    std::size_t Index;
};

struct InputState {
    Input* Device;
};
} // namespace

void World::BindInput(Input& input) { world_.set<InputState>({&input}); }

Input& World::GetInput() const {
    const auto* state = world_.try_get<InputState>();
    if (!state) {
        log::Fatal("No input device bound to this world");
    }
    return *state->Device;
}

World::World() {
    world_.set<Time>({});
    world_.set_ctx(&context_);
    world_.import<CoreModule>();

    // Recycled Flecs IDs can sort later registrations before earlier ones.
    // Include systems registered directly by imported Flecs modules too.
    world_.observer().with(flecs::System).event(flecs::OnAdd).each([this](flecs::entity system) {
        system.set<SystemOrder>({next_order_++});
    });
    auto pipeline = world_.pipeline()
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
    world_.set_pipeline(pipeline);
}

Entity World::AddEntity() { return Entity(world_.entity().add<Entity::SceneEntity>()); }

bool World::DestroyEntity(Entity entity) {
    if (entity.handle_.world().c_ptr() != world_.c_ptr() || !entity.IsValid()) {
        return false;
    }
    entity.RemoveParent();
    entity.DetachChildren();
    entity.handle_.destruct();
    return true;
}

void World::Update(float delta_time) {
    world_.get_mut<Time>().DeltaTime = delta_time;
    // Systems added by a callback start on the next update.
    const auto count = systems_.size();
    while (started_count_ < count) {
        systems_[started_count_].Native.enable();
        ++started_count_;
    }

    // Frame boundaries let Flecs resume a rebuilt pipeline at the right system.
    // Pass the original timestep to the pipeline even when frame_begin measures it.
    world_.frame_begin(delta_time);
    world_.run_pipeline(0, delta_time);
    world_.frame_end();
    if (context_.Failure) {
        std::rethrow_exception(std::exchange(context_.Failure, {}));
    }
}

} // namespace slop
