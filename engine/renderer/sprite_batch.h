#pragma once

#include "engine/rhi/graphics_pipeline.h"
#include "engine/rhi/index_buffer.h"
#include "engine/rhi/transfer_buffer.h"
#include "engine/rhi/vertex_buffer.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace slop {

struct RenderContext;
class CommandBuffer;
class RenderPass;
class Sampler;
struct SpriteRenderItem;

class SpriteBatch final {
public:
    // Matches the explicit sampler bindings in sprite.slang.
    static constexpr std::uint32_t texture_slots = 16;

    [[nodiscard]] static VertexLayout GetLayout();
    void Init(RenderContext& context);
    void Upload(RenderContext& context, CommandBuffer& commands,
                std::span<const SpriteRenderItem> sprites);
    void Draw(RenderPass& pass, const Sampler& sampler, const Texture& white_texture) const;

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
        std::array<const Texture*, texture_slots> Textures{};
        std::uint32_t TextureCount = 0;
    };

    std::vector<SpriteVertex> vertices_;
    std::vector<std::unique_ptr<VertexBuffer>> vertex_buffers_;
    std::vector<DrawRange> draws_;
    std::unique_ptr<TransferBuffer> transfer_;
    std::unique_ptr<IndexBuffer> index_buffer_;
};

} // namespace slop
