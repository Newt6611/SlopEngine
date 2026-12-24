#pragma once

#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/sprite_batch.h"
#include "engine/rhi/sampler.h"
#include "engine/rhi/texture.h"

#include <memory>

namespace slop {

class SpritePass final {
public:
    void Init(RenderContext& context);
    void Render(RenderContext& context, CommandBuffer& commands, const RenderScene& scene,
                const Camera& camera, const ColorAttachment& target);

private:
    SpriteBatch sprite_batch_;
    std::unique_ptr<Sampler> sampler_;
    std::unique_ptr<Texture> white_texture_;
    std::unique_ptr<GraphicsPipeline> pipeline_;
};

} // namespace slop
