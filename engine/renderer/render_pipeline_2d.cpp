#include "engine/renderer/render_pipeline_2d.h"

#include "engine/renderer/sprite_pass.h"

#include <glm/common.hpp>
#include <glm/gtc/color_space.hpp>

namespace slop {

void RenderPipeline2D::Init(RenderContext& context) {
    const auto clear = context.NeedsSRGBEncoding() ? background_srgb_
                                                     : glm::convertSRGBToLinear(background_srgb_);
    background_.ClearColor = {clear.r, clear.g, clear.b, 1.0f};
}

void RenderPipeline2D::Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                              const Camera& camera) {
    background_.Texture = frame.ColorTarget;
    frame.SpritePass.Render(context, frame.Commands, scene, camera, background_);
}

} // namespace slop
