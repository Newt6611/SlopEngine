#pragma once

#include <box2d/id.h>

namespace slop {

// Runtime handles only. The owning Box2D world also destroys any remaining bodies.
struct PhysicsBody2D {
    b2BodyId Body{};
    b2ShapeId Box{};
};

} // namespace slop
