#pragma once

#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/sprite_batch.h"
#include "engine/rhi/sampler.h"
#include "engine/rhi/texture.h"

#include <memory>
#include <optional>

namespace slop {

class SpritePass final {
public:
    void Init(RenderContext& context, std::optional<TextureFormat> color_format = std::nullopt);
    void Render(RenderContext& context, CommandBuffer& commands, const RenderScene& scene,
                const Camera& camera, const ColorAttachment& target);

    // Replay a single-texture range from the last Render using the currently bound pipeline.
    void DrawRange(RenderPass& pass, std::size_t first, std::size_t count, const Texture* image,
                   Filter filter) const;

private:
    SpriteBatch sprite_batch_;
    std::unique_ptr<Sampler> nearest_, linear_;
    std::unique_ptr<Texture> white_texture_;
    std::unique_ptr<GraphicsPipeline> pipeline_;
};

} // namespace slop
