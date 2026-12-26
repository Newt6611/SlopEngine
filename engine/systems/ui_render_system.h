#pragma once

#include <flecs.h>

#include "engine/ecs/phases.h"

namespace slop {

class Canvas2D;

class UIRenderSystem final {
public:
    explicit UIRenderSystem(Canvas2D& canvas) : canvas_(canvas) {}

    void Update(flecs::world& world);

private:
    Canvas2D& canvas_;
};

} // namespace slop
