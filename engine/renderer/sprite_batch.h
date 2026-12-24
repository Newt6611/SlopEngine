#pragma once

#include "engine/rhi/graphics_pipeline.h"
#include "engine/rhi/index_buffer.h"
#include "engine/rhi/transfer_buffer.h"
#include "engine/rhi/vertex_buffer.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <memory>
#include <span>
#include <vector>

namespace slop {

struct RenderContext;
class CommandBuffer;
class RenderPass;
struct SpriteRenderItem;

class SpriteBatch final {
public:
    [[nodiscard]] static VertexLayout GetLayout();
    void Init(RenderContext& context);
    void Upload(RenderContext& context, CommandBuffer& commands,
                std::span<const SpriteRenderItem> sprites);
    void Draw(RenderPass& pass) const;

private:
    struct SpriteVertex {
        glm::vec2 Position;
        glm::vec4 Color;
        glm::vec2 UV;
    };

    std::vector<SpriteVertex> vertices_;
    std::vector<std::unique_ptr<VertexBuffer>> vertex_buffers_;
    std::size_t sprite_count_ = 0;
    std::unique_ptr<TransferBuffer> transfer_;
    std::unique_ptr<IndexBuffer> index_buffer_;
};

} // namespace slop
