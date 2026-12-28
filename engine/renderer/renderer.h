#pragma once

#include "engine/renderer/canvas_renderer.h"
#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/sprite_pass.h"

#ifdef SLOP_DEBUG_OVERLAY
#include "engine/debug/debug_overlay.h"
#endif

#include <memory>

namespace slop {

class Canvas2D;

class Renderer final {
public:
    Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets);

    Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets,
             std::unique_ptr<RenderPipeline> pipeline);

    // Snapshot of the last submitted Render call. Zero before rendering or when minimized.
    [[nodiscard]] RenderStats GetLastFrameStats() const { return last_frame_stats_; }

    void SetPipeline(std::unique_ptr<RenderPipeline> pipeline);
    void Render(const RenderScene& scene, const Camera& camera, bool preview_light = false);
    void Render(const RenderScene& scene, const Camera& camera, const Canvas2D& canvas,
                bool preview_light = false);

private:
    void RenderInternal(const RenderScene& scene, const Camera& camera, bool preview_light,
                        const Canvas2D* canvas);

    RenderStats last_frame_stats_{};
    RenderContext context_;
    SpritePass sprite_pass_;
    CanvasRenderer canvas_renderer_;
    std::unique_ptr<RenderPipeline> pipeline_;
#ifdef SLOP_DEBUG_OVERLAY
    std::unique_ptr<DebugOverlay> overlay_;
#endif
};

} // namespace slop
