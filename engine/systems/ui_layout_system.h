#pragma once

#include "engine/ecs/phases.h"

namespace slop {

class World;
class Canvas2D;

class UILayoutSystem final {
public:
    explicit UILayoutSystem(const Canvas2D& canvas) : canvas_(canvas) {}

private:
    friend class World;
    using Phase = phase::UILayout;
    void Update(World& world);

    const Canvas2D& canvas_;
};

} // namespace slop
