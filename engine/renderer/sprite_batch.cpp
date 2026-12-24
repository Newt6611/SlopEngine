#include "engine/renderer/sprite_batch.h"

#include "engine/core/logger.h"
#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"

#include <glm/gtc/color_space.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace slop {
namespace {

// A 16-bit index can address 65,536 vertices. Larger scenes reuse the same
// index pattern with a different base vertex for each draw.
constexpr std::uint32_t max_quads_per_draw = 65536 / 4;

} // namespace

VertexLayout SpriteBatch::GetLayout() {
    static constexpr VertexAttribute attributes[] = {
        {0, VertexFormat::FLOAT2, offsetof(SpriteVertex, Position)},
        {1, VertexFormat::FLOAT4, offsetof(SpriteVertex, Color)},
    };
    return {sizeof(SpriteVertex), attributes};
}

void SpriteBatch::Upload(RenderContext& context, CommandBuffer& commands,
                         std::span<const SpriteRenderItem> sprites) {
    vertices_.clear();
    if (sprites.empty()) {
        return;
    }
    if (sprites.size() > UINT32_MAX / (4 * sizeof(SpriteVertex))) {
        log::Fatal("Sprite vertices exceed the RHI buffer size limit");
    }

    constexpr std::array<glm::vec2, 4> corners{
        {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}}};
    vertices_.reserve(sprites.size() * 4);
    for (const auto& sprite : sprites) {
        auto color = sprite.Color;
        if (!context.Swapchain.EncodesSRGB()) {
            color = glm::convertLinearToSRGB(color);
        }
        for (const auto& corner : corners) {
            const auto world = sprite.ModelToWorld * glm::vec4(corner * sprite.Size, 0.0f, 1.0f);
            vertices_.push_back({glm::vec2(world), color});
        }
    }

    UploadBatch upload;
    const auto vertex_bytes = std::as_bytes(std::span(vertices_));
    if (!vertex_buffer_ || vertex_buffer_->GetSize() != vertex_bytes.size()) {
        vertex_buffer_ =
            context.Device.CreateVertexBuffer(static_cast<std::uint32_t>(vertex_bytes.size()));
    }
    upload.Add(vertex_bytes, *vertex_buffer_);

    const auto quads = std::min(static_cast<std::uint32_t>(sprites.size()), max_quads_per_draw);
    std::vector<std::uint16_t> indices;
    if (!index_buffer_ || index_buffer_->GetSize() < quads * 6 * sizeof(std::uint16_t)) {
        indices.reserve(quads * 6);
        for (std::uint32_t i = 0; i < quads; ++i) {
            for (auto corner : {0, 1, 2, 2, 3, 0}) {
                indices.push_back(static_cast<std::uint16_t>(4 * i + corner));
            }
        }
        const auto bytes = std::as_bytes(std::span(indices));
        index_buffer_ = context.Device.CreateIndexBuffer(static_cast<std::uint32_t>(bytes.size()));
        upload.Add(bytes, *index_buffer_);
    }

    auto pass = commands.BeginCopyPass();
    upload.Record(context.Device, *pass);
}

void SpriteBatch::Draw(RenderPass& pass) const {
    if (vertices_.empty()) {
        return;
    }
    pass.BindVertexBuffer(*vertex_buffer_);
    pass.BindIndexBuffer(*index_buffer_);
    const auto count = static_cast<std::uint32_t>(vertices_.size() / 4);
    for (std::uint32_t first = 0; first < count; first += max_quads_per_draw) {
        const auto quads = std::min(count - first, max_quads_per_draw);
        pass.DrawIndexed(quads * 6, 0, first * 4);
    }
}

} // namespace slop
