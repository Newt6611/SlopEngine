#include "engine/renderer/renderer.h"

#include "engine/core/logger.h"
#include "engine/renderer/forward_render_pipeline.h"
#include "engine/rhi/device.h"

#include <utility>

namespace slop {

Renderer::Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets)
    : device_(device), swapchain_(swapchain), assets_(assets),
      pipeline_(std::make_unique<ForwardRenderPipeline>()) {}

void Renderer::SetPipeline(std::unique_ptr<RenderPipeline> pipeline) {
    if (!pipeline) {
        log::Fatal("Renderer requires a render pipeline");
    }
    pipeline_ = std::move(pipeline);
}

void Renderer::Render(const RenderScene& scene, const Camera& camera, bool preview_light) {
    auto commands = device_.CreateCommandBuffer();
    const auto size = commands->AcquireSwapchainTexture(swapchain_);
    if (size.Width && size.Height) {
        RenderContext context{device_, swapchain_, assets_, *commands, size, preview_light};
        pipeline_->Render(context, scene, camera);
    }
    commands->Submit();
}

} // namespace slop
