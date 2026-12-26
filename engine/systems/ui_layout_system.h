#pragma once

#include <flecs.h>

#include "engine/ecs/phases.h"

namespace slop {

class Canvas2D;

class UILayoutSystem final {
public:
    explicit UILayoutSystem(const Canvas2D& canvas) : canvas_(canvas) {}

    void Update(flecs::world& world);

private:
    const Canvas2D& canvas_;
};

} // namespace slop
