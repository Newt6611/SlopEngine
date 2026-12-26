#include "engine/ecs/world.h"

#include "engine/core/logger.h"

#include <exception>

namespace slop {

World::~World() {
    // Unwind in reverse registration order while the Flecs world is still alive.
    for (auto i = systems_.size(); i > 0; --i) {
        try {
            systems_[i - 1]->OnDestroy();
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
        systems_[started_count_]->OnStart();
        ++started_count_;
    }
    for (std::size_t i = 0; i < count; ++i) {
        systems_[i]->OnUpdate(delta_time);
    }
}

} // namespace slop
