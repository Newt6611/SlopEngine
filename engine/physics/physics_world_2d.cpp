#include "engine/physics/physics_world_2d.h"

#include "engine/core/logger.h"

#include <box2d/box2d.h>

namespace slop {

PhysicsWorld2D::PhysicsWorld2D() {
    const auto definition = b2DefaultWorldDef();
    id_ = b2CreateWorld(&definition);
    if (!b2World_IsValid(id_))
        log::Fatal("Failed to create Box2D world");
}

PhysicsWorld2D::~PhysicsWorld2D() {
    b2DestroyWorld(id_);
}

} // namespace slop
