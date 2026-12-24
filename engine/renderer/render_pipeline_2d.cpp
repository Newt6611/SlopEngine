#include "engine/renderer/render_pipeline_2d.h"

#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/renderer/render_scene.h"
#include "engine/rhi/device.h"

#include <glm/gtc/color_space.hpp>

namespace slop {

void RenderPipeline2D::Init(RenderContext& context) {
    const auto& vertex =
        context.Assets.LoadShader("sprite", ShaderStage::VERTEX, {.UniformBuffers = 1});
    const auto& fragment = context.Assets.LoadShader("sprite", ShaderStage::FRAGMENT);
    pipeline_ = context.Device.CreateGraphicsPipeline(&context.Swapchain, vertex, fragment,
                                                      SpriteBatch::GetLayout());
    batch_.Init(context);

    const glm::vec3 background{0.06f, 0.08f, 0.16f};
    const auto clear =
        context.Swapchain.EncodesSRGB() ? glm::convertSRGBToLinear(background) : background;
    background_.ClearColor = {clear.r, clear.g, clear.b, 1.0f};
}

void RenderPipeline2D::Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                              const Camera& camera) {
    batch_.Upload(context, frame.Commands, scene.Sprites);
    auto pass = frame.Commands.BeginRenderPass(background_);
    pass->BindGraphicsPipeline(*pipeline_);
    auto view = camera;
    view.SetAspectRatio(pass->GetAspectRatio());
    const auto view_projection = view.GetViewProjectionMatrix();
    frame.Commands.PushVertexUniformData(0, std::as_bytes(std::span{&view_projection, 1}));
    batch_.Draw(*pass);
}

} // namespace slop
