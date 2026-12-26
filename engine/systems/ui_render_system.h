#pragma once

#include "engine/ecs/phases.h"

namespace slop {

class World;
class Canvas2D;

class UIRenderSystem final {
public:
    explicit UIRenderSystem(Canvas2D& canvas) : canvas_(canvas) {}

private:
    friend class World;
    using Phase = phase::UIRender;
    void Update(World& world);

    Canvas2D& canvas_;
};

} // namespace slop
