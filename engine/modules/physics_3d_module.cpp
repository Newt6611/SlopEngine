#include "engine/modules/modules.h"

#include "engine/physics/physics_world_3d.h"

namespace slop {

Physics3DModule::Physics3DModule(flecs::world& ecs) {
    ecs.import<TransformModule>();
    ecs.emplace<PhysicsWorld3D>();
}

} // namespace slop
