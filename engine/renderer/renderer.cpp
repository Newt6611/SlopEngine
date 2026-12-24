#include "engine/renderer/renderer.h"

#include "engine/core/logger.h"
#include "engine/renderer/forward_render_pipeline.h"
#include "engine/rhi/device.h"

#include <utility>

namespace slop {

Renderer::Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets)
    : Renderer(device, swapchain, assets, std::make_unique<ForwardRenderPipeline>()) {}

Renderer::Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets,
                   std::unique_ptr<RenderPipeline> pipeline)
    : context_{device, swapchain, assets} {
    SetPipeline(std::move(pipeline));
}

void Renderer::SetPipeline(std::unique_ptr<RenderPipeline> pipeline) {
    if (!pipeline) {
        log::Fatal("Renderer requires a render pipeline");
    }
    pipeline->Init(context_);
    pipeline_ = std::move(pipeline);
}

void Renderer::Render(const RenderScene& scene, const Camera& camera, bool preview_light) {
    auto commands = context_.Device.CreateCommandBuffer();
    const auto size = commands->AcquireSwapchainTexture(context_.Swapchain);
    if (size.Width && size.Height) {
        RenderFrame frame{*commands, size, preview_light};
        pipeline_->Render(context_, frame, scene, camera);
    }
    commands->Submit();
}

} // namespace slop
