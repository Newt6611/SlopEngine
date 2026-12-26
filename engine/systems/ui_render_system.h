#pragma once

namespace slop {

class World;
class Canvas2D;

class UIRenderSystem final {
public:
    explicit UIRenderSystem(Canvas2D& canvas) : canvas_(canvas) {}

private:
    friend class World;
    void Update(World& world);

    Canvas2D& canvas_;
};

} // namespace slop
