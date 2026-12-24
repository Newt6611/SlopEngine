#include "engine/renderer/render_pipeline_2d.h"

#include "engine/renderer/sprite_pass.h"

#include <glm/common.hpp>
#include <glm/gtc/color_space.hpp>

namespace slop {

void RenderPipeline2D::Init(RenderContext& context) {
    const glm::vec3 background{0.06f, 0.08f, 0.16f};
    const auto clear =
        context.Swapchain.EncodesSRGB() ? glm::convertSRGBToLinear(background) : background;
    background_.ClearColor = {clear.r, clear.g, clear.b, 1.0f};
}

void RenderPipeline2D::Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                              const Camera& camera) {
    frame.SpritePass.Render(context, frame.Commands, scene, camera, background_);
}

} // namespace slop
