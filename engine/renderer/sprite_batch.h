#pragma once

#include "engine/renderer/render_scene.h"
#include "engine/rhi/buffer.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <vector>

namespace slop {

struct RenderContext;
class CommandBuffer;
class RenderPass;
class Sampler;

class SpriteBatch final {
public:
    // Matches the explicit sampler bindings in sprite.slang.
    static constexpr std::uint32_t texture_slots = 16;

    [[nodiscard]] static VertexLayout GetLayout();
    void Init(RenderContext& context, std::optional<TextureFormat> format);
    void Upload(RenderContext& context, CommandBuffer& commands,
                std::span<const SpriteRenderItem> sprites);
    // Reuse the last upload with a caller-supplied pipeline and bindings.
    void DrawGeometry(RenderPass& pass, std::size_t first, std::size_t count) const;
    void Draw(CommandBuffer& commands, RenderPass& pass, bool encode_srgb,
              const GraphicsPipeline& sprites, const Sampler& sampler,
              const Texture& white_texture) const;

private:
    struct SpriteVertex {
        glm::vec2 Position;
        glm::vec4 Color;
        glm::vec3 UVAndSlot;
    };

    struct DrawRange {
        std::size_t Buffer;
        std::uint32_t FirstIndex;
        std::uint32_t IndexCount = 0;
        QuadEffect Effect{};
        std::array<const Texture*, texture_slots> Textures{};
        std::uint32_t TextureCount = 0;
    };

    std::optional<TextureFormat> format_;
    std::map<std::pair<const Shader*, BlendMode>, std::unique_ptr<GraphicsPipeline>> pipelines_;
    std::size_t sprite_count_ = 0;
    std::vector<SpriteVertex> vertices_;
    std::vector<std::unique_ptr<Buffer>> vertex_buffers_;
    std::vector<DrawRange> draws_;
    std::unique_ptr<Buffer> transfer_;
    std::unique_ptr<Buffer> index_buffer_;
};

} // namespace slop
