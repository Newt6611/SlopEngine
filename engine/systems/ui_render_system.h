#pragma once

#include "engine/ecs/system.h"

namespace slop {

class Canvas2D;

class UIRenderSystem final : public System {
public:
    explicit UIRenderSystem(Canvas2D& canvas) : canvas_(canvas) {}

private:
    void OnUpdate(float delta_time) override;

    Canvas2D& canvas_;
};

} // namespace slop
