#include "engine/renderer/renderer.h"

#include "engine/core/logger.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/forward_render_pipeline.h"
#include "engine/rhi/device.h"

#include <stdexcept>
#include <utility>

namespace slop {

Renderer::Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets)
    : Renderer(device, swapchain, assets, std::make_unique<ForwardRenderPipeline>()) {}

Renderer::Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets,
                   std::unique_ptr<RenderPipeline> pipeline)
    : Renderer({device, swapchain, assets}, std::move(pipeline)) {}

Renderer::Renderer(RenderContext context, std::unique_ptr<RenderPipeline> pipeline)
    : context_(context) {
    if (context_.OutputFormat && !IsRGBA8(*context_.OutputFormat) &&
        *context_.OutputFormat != TextureFormat::RGBA16_FLOAT)
        throw std::invalid_argument("Renderer requires an RGBA output format");
    sprite_pass_.Init(context_, context_.OutputFormat);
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
    RenderInternal(scene, camera, preview_light, nullptr);
}

void Renderer::Render(const RenderScene& scene, const Camera& camera, const Canvas2D& canvas,
                      bool preview_light) {
    RenderInternal(scene, camera, preview_light, &canvas);
}

void Renderer::RenderInternal(const RenderScene& scene, const Camera& camera, bool preview_light,
                              const Canvas2D* canvas) {
    if (context_.OutputFormat)
        throw std::logic_error("Use RenderTo with a texture renderer");
    auto commands = context_.Device.CreateCommandBuffer();
    const auto size = commands->AcquireSwapchainTexture(context_.Swapchain);
    if (size.Width && size.Height) {
        RenderFrame frame{*commands, size, preview_light, sprite_pass_};
        Record(frame, scene, camera, canvas);
    }
    commands->Submit();
    last_frame_stats_ = commands->GetRenderStats();
}

void Renderer::RenderTo(CommandBuffer& commands, const Texture& target, const RenderScene& scene,
                        const Camera& camera, const Canvas2D* canvas) {
    if (context_.OutputFormat != target.GetFormat() ||
        !HasUsage(target.GetUsage(), TextureUsageFlags::COLOR_TARGET))
        throw std::invalid_argument("RenderTo requires a color target matching the renderer format");
    RenderFrame frame{commands, {target.GetWidth(), target.GetHeight()}, scene.PreviewLight,
                      sprite_pass_, &target};
    Record(frame, scene, camera, canvas);
}

void Renderer::Record(RenderFrame& frame, const RenderScene& scene, const Camera& camera,
                      const Canvas2D* canvas) {
    pipeline_->Render(context_, frame, scene, camera);
    // A canvas used as the main scene must not be composited a second time.
    if (canvas && &scene != &canvas->GetScene())
        canvas_renderer_.Render(context_, frame, *canvas);
}

} // namespace slop
