#include "engine/renderer/renderer.h"

#include "engine/core/logger.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/forward_render_pipeline.h"
#include "engine/rhi/device.h"

#ifdef SLOP_DEBUG_OVERLAY
#include "engine/rhi/sdl_swapchain.h"
#endif

#include <utility>

namespace slop {

Renderer::Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets)
    : Renderer(device, swapchain, assets, std::make_unique<ForwardRenderPipeline>()) {}

Renderer::Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets,
                   std::unique_ptr<RenderPipeline> pipeline)
    : context_{device, swapchain, assets} {
    sprite_pass_.Init(context_);
    SetPipeline(std::move(pipeline));
#ifdef SLOP_DEBUG_OVERLAY
    if (const auto* sdl = dynamic_cast<const SDLSwapchain*>(&swapchain))
        overlay_ = std::make_unique<DebugOverlay>(*sdl);
#endif
}

void Renderer::SetPipeline(std::unique_ptr<RenderPipeline> pipeline) {
    if (!pipeline) {
        log::Fatal("Renderer requires a render pipeline");
    }
    pipeline->Init(context_);
    pipeline_ = std::move(pipeline);
}

void Renderer::Render(const RenderScene& scene, const Camera& camera, bool preview_light) {
    RenderInternal(scene, camera, preview_light, nullptr);
}

void Renderer::Render(const RenderScene& scene, const Camera& camera, const Canvas2D& canvas,
                      bool preview_light) {
    RenderInternal(scene, camera, preview_light, &canvas);
}

void Renderer::RenderInternal(const RenderScene& scene, const Camera& camera, bool preview_light,
                              const Canvas2D* canvas) {
    auto commands = context_.Device.CreateCommandBuffer();
    const auto size = commands->AcquireSwapchainTexture(context_.Swapchain);
    if (size.Width && size.Height) {
        RenderFrame frame{*commands, size, preview_light, sprite_pass_};
        pipeline_->Render(context_, frame, scene, camera);
        if (canvas) {
            canvas_renderer_.Render(context_, frame, *canvas);
        }
#ifdef SLOP_DEBUG_OVERLAY
        if (overlay_)
            overlay_->Render(*commands, last_frame_stats_);
#endif
    }
    commands->Submit();
    last_frame_stats_ = commands->GetRenderStats();
}

} // namespace slop
