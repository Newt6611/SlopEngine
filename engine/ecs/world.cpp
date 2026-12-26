#include "engine/ecs/world.h"

#include "engine/core/logger.h"
#include "engine/modules/modules.h"

#include <exception>

namespace slop {

namespace {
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
    // Keep legacy gameplay callbacks in registration order within one phase.
    world_.system<>("GameplaySystems")
        .kind<phase::Gameplay>()
        .immediate()
        .run([this](flecs::iter& it) {
            detail::InvokeSystem(it, [&] {
                for (std::size_t i = 0; i < started_count_; ++i) {
                    if (auto* custom = systems_[i].Custom) {
                        custom->OnUpdate(it.delta_time());
                    }
                }
            });
        });
}

World::~World() {
    // Unwind in reverse registration order while the Flecs world is still alive.
    for (auto i = systems_.size(); i > 0; --i) {
        try {
            if (auto* custom = systems_[i - 1].Custom) {
                custom->OnDestroy();
            }
        } catch (const std::exception& error) {
            log::Error("System cleanup failed: {}", error.what());
        } catch (...) {
            log::Error("System cleanup failed with an unknown exception");
        }
    }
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
        if (auto* custom = systems_[started_count_].Custom) {
            custom->OnStart();
        } else {
            systems_[started_count_].Native.enable();
        }
        ++started_count_;
    }

    // Run the default Flecs pipeline with the caller's exact timestep, including zero.
    world_.run_pipeline(0, delta_time);
    if (context_.Failure) {
        std::rethrow_exception(std::exchange(context_.Failure, {}));
    }
}

} // namespace slop
