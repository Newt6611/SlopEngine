#include "engine/renderer/canvas_renderer.h"

#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/sprite_pass.h"

namespace slop {

void CanvasRenderer::Render(RenderContext& context, RenderFrame& frame,
                            const Canvas2D& canvas) const {
    if (canvas.GetScene().SpriteItems.empty()) {
        return;
    }

    // Keep the world color, leaving its depth buffer out of the screen-space pass.
    frame.SpritePass.Render(context, frame.Commands, canvas.GetScene(), canvas.GetCamera(),
                            {.Texture = frame.ColorTarget, .LoadOp = LoadOp::LOAD});
}

} // namespace slop
