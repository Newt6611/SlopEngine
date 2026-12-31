#include "engine/physics/physics_world_2d.h"

#include "engine/core/logger.h"

#include <box2d/box2d.h>

#include <algorithm>

namespace slop {

PhysicsWorld2D::PhysicsWorld2D() {
    const auto definition = b2DefaultWorldDef();
    id_ = b2CreateWorld(&definition);
    if (!b2World_IsValid(id_))
        log::Fatal("Failed to create Box2D world");
}

PhysicsWorld2D::~PhysicsWorld2D() { b2DestroyWorld(id_); }

void PhysicsWorld2D::Prepare(float delta_seconds) {
    // Limit catch-up after a long pause, keeping the fractional time for the next frame.
    accumulator_ += std::clamp(delta_seconds, 0.f, .25f);
    steps_ = static_cast<int>(accumulator_ / step);
    accumulator_ -= steps_ * step;
}

void PhysicsWorld2D::Advance() {
    constexpr int substeps = 4;
    for (int i = 0; i < steps_; ++i)
        b2World_Step(id_, static_cast<float>(step), substeps);
}

} // namespace slop
