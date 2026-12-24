#pragma once

#include "engine/ecs/system.h"

namespace slop {

class Canvas2D;

class UILayoutSystem final : public System {
public:
    explicit UILayoutSystem(const Canvas2D& canvas) : canvas_(canvas) {}

private:
    void OnUpdate(float delta_time) override;

    const Canvas2D& canvas_;
};

} // namespace slop
