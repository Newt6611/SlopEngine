#pragma once

#include <box2d/id.h>

namespace slop {

class PhysicsWorld2D final {
public:
    PhysicsWorld2D();
    ~PhysicsWorld2D();

    PhysicsWorld2D(const PhysicsWorld2D&) = delete;
    PhysicsWorld2D& operator=(const PhysicsWorld2D&) = delete;

    // Prepare the frame before assigning kinematic velocities.
    void Prepare(float delta_seconds);
    [[nodiscard]] float SimulationTime() const { return static_cast<float>(steps_ * step); }
    [[nodiscard]] int StepCount() const { return steps_; }
    void Step();
    [[nodiscard]] b2WorldId GetId() const { return id_; }

private:
    b2WorldId id_;
    static constexpr double step = 1.0 / 60.0;
    double accumulator_ = 0;
    int steps_ = 0;
};

} // namespace slop
