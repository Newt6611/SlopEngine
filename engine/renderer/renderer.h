#pragma once

#include "engine/renderer/canvas_renderer.h"
#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/sprite_pass.h"

#include <memory>

namespace slop {

class Canvas2D;

class Renderer final {
public:
    Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets);

    Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets,
             std::unique_ptr<RenderPipeline> pipeline);

    Renderer(RenderContext context, std::unique_ptr<RenderPipeline> pipeline);

    [[nodiscard]] Device& GetDevice() const { return context_.Device; }

    // Snapshot of the last submitted Render call. Zero before rendering or when minimized.
    [[nodiscard]] RenderStats GetLastFrameStats() const { return last_frame_stats_; }

    void SetPipeline(std::unique_ptr<RenderPipeline> pipeline);
    void Render(const RenderScene& scene, const Camera& camera, bool preview_light = false);
    void Render(const RenderScene& scene, const Camera& camera, const Canvas2D& canvas,
                bool preview_light = false);

    // Record into the host's command buffer without acquiring or submitting a drawable.
    void RenderTo(CommandBuffer& commands, const Texture& target, const RenderScene& scene,
                  const Camera& camera, const Canvas2D* canvas = nullptr);

private:
    void Record(RenderFrame& frame, const RenderScene& scene, const Camera& camera,
                const Canvas2D* canvas);
    void RenderInternal(const RenderScene& scene, const Camera& camera, bool preview_light,
                        const Canvas2D* canvas);

    RenderStats last_frame_stats_{};
    RenderContext context_;
    SpritePass sprite_pass_;
    CanvasRenderer canvas_renderer_;
    std::unique_ptr<RenderPipeline> pipeline_;
};

} // namespace slop
