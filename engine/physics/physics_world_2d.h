#pragma once

#include <box2d/id.h>

namespace slop {

class PhysicsWorld2D final {
public:
    PhysicsWorld2D();
    ~PhysicsWorld2D();

    PhysicsWorld2D(const PhysicsWorld2D&) = delete;
    PhysicsWorld2D& operator=(const PhysicsWorld2D&) = delete;

    [[nodiscard]] b2WorldId GetId() const { return id_; }

private:
    b2WorldId id_;
};

} // namespace slop
