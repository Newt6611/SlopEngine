#include "engine/ecs/world.h"

#include "engine/core/logger.h"

#include <exception>

namespace slop {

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
    // Systems added by a callback start on the next update.
    const auto count = systems_.size();
    while (started_count_ < count) {
        if (auto* custom = systems_[started_count_].Custom) {
            custom->OnStart();
        }
        ++started_count_;
    }
    for (std::size_t i = 0; i < count; ++i) {
        if (auto* custom = systems_[i].Custom) {
            custom->OnUpdate(delta_time);
        } else {
            // A callback can grow systems_, so run from a copy of the handle.
            const auto native = systems_[i].Native;
            std::exception_ptr failure;
            native.run(delta_time, &failure);
            if (failure) {
                std::rethrow_exception(failure);
            }
        }
    }
}

} // namespace slop
