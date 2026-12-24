#include "engine/renderer/sprite_batch.h"

#include "engine/core/logger.h"
#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace slop {
namespace {

constexpr std::uint32_t max_sprites = 10000;
constexpr std::uint32_t max_vertices = max_sprites * 4;
constexpr std::uint32_t max_indices = max_sprites * 6;
static_assert(max_vertices - 1 <= UINT16_MAX);

} // namespace

VertexLayout SpriteBatch::GetLayout() {
    static constexpr VertexAttribute attributes[] = {
        {0, VertexFormat::FLOAT2, offsetof(SpriteVertex, Position)},
        {1, VertexFormat::FLOAT4, offsetof(SpriteVertex, Color)},
        {2, VertexFormat::FLOAT2, offsetof(SpriteVertex, UV)},
    };
    return {sizeof(SpriteVertex), attributes};
}

void SpriteBatch::Init(RenderContext& context) {
    vertices_.reserve(max_vertices);
    transfer_ = context.Device.CreateTransferBuffer(max_vertices * sizeof(SpriteVertex));
    vertex_buffers_.push_back(context.Device.CreateVertexBuffer(transfer_->GetSize()));
    index_buffer_ = context.Device.CreateIndexBuffer(max_indices * sizeof(std::uint16_t));

    // Every batch starts at vertex zero and shares the same index pattern.
    std::vector<std::uint16_t> indices;
    indices.reserve(max_indices);
    for (std::uint32_t i = 0; i < max_sprites; ++i) {
        for (auto corner : {0, 1, 2, 2, 3, 0}) {
            indices.push_back(static_cast<std::uint16_t>(4 * i + corner));
        }
    }
    UploadBatch upload;
    upload.Add(std::as_bytes(std::span(indices)), *index_buffer_);
    upload.Submit(context.Device);
}

void SpriteBatch::Upload(RenderContext& context, CommandBuffer& commands,
                         std::span<const SpriteRenderItem> sprites) {
    sprite_count_ = sprites.size();
    if (sprites.empty()) {
        return;
    }

    constexpr std::array<glm::vec2, 4> corners{
        {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}}};
    const auto* texture = sprites.front().Texture;
    auto pass = commands.BeginCopyPass();
    std::size_t batch = 0;
    while (!sprites.empty()) {
        // All copies precede the render pass, so each draw needs its own destination.
        if (batch == vertex_buffers_.size()) {
            vertex_buffers_.push_back(context.Device.CreateVertexBuffer(transfer_->GetSize()));
        }
        const auto count = std::min<std::size_t>(sprites.size(), max_sprites);
        vertices_.clear();
        for (const auto& sprite : sprites.first(count)) {
            if (sprite.Texture != texture) {
                log::Fatal("All sprites must share one texture in this pipeline");
            }
            for (const auto& corner : corners) {
                const auto world =
                    sprite.ModelToWorld * glm::vec4(corner * sprite.Size, 0.0f, 1.0f);
                // World Y points up, while the first image row is at V = 0.
                const glm::vec2 uv{corner.x + 0.5f, 0.5f - corner.y};
                vertices_.push_back(
                    {glm::vec2(world), sprite.Color, glm::mix(sprite.UVMin, sprite.UVMax, uv)});
            }
        }

        const auto bytes = std::as_bytes(std::span(vertices_));
        auto mapped = transfer_->Map();
        std::memcpy(mapped.data(), bytes.data(), bytes.size());
        transfer_->Unmap();
        pass->Upload(*transfer_, 0, *vertex_buffers_[batch], 0,
                     static_cast<std::uint32_t>(bytes.size()), true);
        sprites = sprites.subspan(count);
        ++batch;
    }
}

void SpriteBatch::Draw(RenderPass& pass) const {
    if (sprite_count_ == 0) {
        return;
    }
    pass.BindIndexBuffer(*index_buffer_);
    std::size_t remaining = sprite_count_;
    for (std::size_t batch = 0; remaining > 0; ++batch) {
        const auto count = std::min<std::size_t>(remaining, max_sprites);
        pass.BindVertexBuffer(*vertex_buffers_[batch]);
        pass.DrawIndexed(static_cast<std::uint32_t>(count * 6));
        remaining -= count;
    }
}

} // namespace slop
