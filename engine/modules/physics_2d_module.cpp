#include "engine/modules/modules.h"

#include "engine/physics/physics_world_2d.h"

namespace slop {

Physics2DModule::Physics2DModule(flecs::world& ecs) {
    ecs.import<CoreModule>();
    ecs.emplace<PhysicsWorld2D>();
}

} // namespace slop
