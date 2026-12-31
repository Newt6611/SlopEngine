#pragma once

#include <box2d/box2d.h>
#include <flecs.h>
#include <glm/vec2.hpp>

namespace slop {

// Runtime handles only. The owning Box2D world also destroys any remaining bodies.
struct PhysicsBody2D {
    b2BodyId Body{};
    b2ShapeId Box{};
    b2ShapeId Circle{};
    glm::vec2 LocalScale{1.f};
    bool Initializing = true;
};

inline flecs::entity ShapeOwner(const flecs::world& world, b2ShapeId shape) {
    const auto data = b2Body_GetUserData(b2Shape_GetBody(shape));
    return world.entity(reinterpret_cast<flecs::entity_t>(data));
}

} // namespace slop
