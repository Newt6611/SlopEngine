#pragma once

#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/sprite_batch.h"

#include <memory>

namespace slop {

class RenderPipeline2D final : public RenderPipeline {
public:
    void Init(RenderContext& context) override;
    void Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                const Camera& camera) override;

private:
    ColorAttachment background_;
    SpriteBatch batch_;
    std::unique_ptr<GraphicsPipeline> pipeline_;
};

} // namespace slop
