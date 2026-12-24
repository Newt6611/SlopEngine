#pragma once

#include "engine/renderer/render_pipeline.h"

#include <memory>

namespace slop {

class Renderer final {
public:
    Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets);

    Renderer(Device& device, const Swapchain& swapchain, AssetManager& assets,
             std::unique_ptr<RenderPipeline> pipeline);

    void SetPipeline(std::unique_ptr<RenderPipeline> pipeline);
    void Render(const RenderScene& scene, const Camera& camera, bool preview_light = false);

private:
    RenderContext context_;
    std::unique_ptr<RenderPipeline> pipeline_;
};

} // namespace slop
