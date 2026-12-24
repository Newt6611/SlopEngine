#pragma once

namespace slop {

class Canvas2D;
struct RenderContext;
struct RenderFrame;

class CanvasRenderer final {
public:
    void Render(RenderContext& context, RenderFrame& frame, const Canvas2D& canvas) const;
};

} // namespace slop
