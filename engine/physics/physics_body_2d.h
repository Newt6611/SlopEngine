#pragma once

#include <box2d/id.h>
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

} // namespace slop
