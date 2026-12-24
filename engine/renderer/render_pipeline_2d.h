#pragma once

#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/sprite_batch.h"
#include "engine/rhi/sampler.h"
#include "engine/rhi/texture.h"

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
    std::unique_ptr<Sampler> sampler_;
    std::unique_ptr<Texture> white_texture_;
    std::unique_ptr<GraphicsPipeline> pipeline_;
};

} // namespace slop
