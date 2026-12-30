#include "engine/renderer/sprite_batch.h"

#include "engine/assets/asset_manager.h"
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
#include <utility>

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
        {2, VertexFormat::FLOAT3, offsetof(SpriteVertex, UVAndSlot)},
    };
    return {sizeof(SpriteVertex), attributes};
}

void SpriteBatch::Init(RenderContext& context, std::optional<TextureFormat> format) {
    format_ = format;
    vertices_.reserve(max_vertices);
    transfer_ = context.Device.CreateBuffer(
        {.Size = max_vertices * sizeof(SpriteVertex),
         .Usage = BufferUsageFlags::MAP_WRITE | BufferUsageFlags::COPY_SRC});
    vertex_buffers_.push_back(context.Device.CreateBuffer(
        {.Size = transfer_->GetSize(),
         .Usage = BufferUsageFlags::VERTEX | BufferUsageFlags::COPY_DST}));
    index_buffer_ = context.Device.CreateBuffer(
        {.Size = max_indices * sizeof(std::uint16_t),
         .Usage = BufferUsageFlags::INDEX | BufferUsageFlags::COPY_DST});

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
    draws_.clear();
    sprite_count_ = sprites.size();
    if (sprites.empty()) {
        return;
    }

    constexpr std::array<glm::vec2, 4> corners{{{0, 0}, {1, 0}, {1, 1}, {0, 1}}};
    auto pass = commands.BeginCopyPass();
    std::size_t batch = 0;
    while (!sprites.empty()) {
        // All copies precede the render pass, so each draw needs its own destination.
        if (batch == vertex_buffers_.size()) {
            vertex_buffers_.push_back(context.Device.CreateBuffer(
                {.Size = transfer_->GetSize(),
                 .Usage = BufferUsageFlags::VERTEX | BufferUsageFlags::COPY_DST}));
        }
        const auto count = std::min<std::size_t>(sprites.size(), max_sprites);
        vertices_.clear();
        draws_.push_back({batch, 0, 0, sprites.front().Effect});
        for (const auto& sprite : sprites.first(count)) {
            // Preserve alpha order. A full table can still draw any texture already in it.
            auto& current = draws_.back();
            std::uint32_t slot = 0;
            while (!sprite.CircleInnerRadius && slot < current.TextureCount &&
                   current.Textures[slot] != sprite.Texture) {
                ++slot;
            }
            if (slot == texture_slots || current.Effect != sprite.Effect) {
                const auto first_index = current.FirstIndex + current.IndexCount;
                draws_.push_back({batch, first_index, 0, sprite.Effect});
                slot = 0;
            }
            auto& draw = draws_.back();
            if (sprite.CircleInnerRadius) {
                // Slots 0..15 sample textures. Larger values carry a UNORM16 inner radius
                // through the same flat vertex attribute without consuming a texture slot.
                slot = texture_slots + static_cast<std::uint32_t>(*sprite.CircleInnerRadius * 65535.f + .5f);
            } else if (slot == draw.TextureCount) {
                draw.Textures[slot] = sprite.Texture;
                ++draw.TextureCount;
            }
            draw.IndexCount += 6;

            for (const auto& corner : corners) {
                // Put the pivot at the local origin before applying scale and rotation.
                const auto local = (corner - sprite.Pivot) * sprite.Size;
                const auto world = sprite.ModelToWorld * glm::vec4(local, 0.0f, 1.0f);
                // World Y points up, while the first image row is at V = 0.
                const glm::vec2 uv{corner.x, 1.0f - corner.y};
                vertices_.push_back(
                    {glm::vec2(world),
                     sprite.Color,
                     {glm::mix(sprite.UVMin, sprite.UVMax, uv), static_cast<float>(slot)}});
            }
        }

        const auto bytes = std::as_bytes(std::span(vertices_));
        auto mapped = transfer_->Map();
        std::memcpy(mapped.data(), bytes.data(), bytes.size());
        transfer_->Unmap();
        pass->CopyBufferToBuffer(*transfer_, *vertex_buffers_[batch],
                                 static_cast<std::uint32_t>(bytes.size()));
        sprites = sprites.subspan(count);
        ++batch;
    }
    pass.reset();

    // A batch belongs to one pass format. Window and offscreen pipelines cannot be shared.
    for (auto& draw : draws_) {
        if (draw.Effect.Rectangle)
            draw.Effect.Fragment = &context.Assets.LoadShader(
                "rectangle", ShaderStage::FRAGMENT, {.UniformBuffers = 1});
        const auto* fragment = draw.Effect.Fragment;
        const auto key = std::pair{fragment, draw.Effect.Blend};
        if (!fragment || pipelines_.contains(key))
            continue;
        const auto& vertex =
            context.Assets.LoadShader("sprite", ShaderStage::VERTEX, {.UniformBuffers = 1});
        pipelines_[key] = context.Device.CreateGraphicsPipeline(
            format_ ? nullptr : &context.Swapchain, vertex, *fragment, GetLayout(),
            {.BlendMode = draw.Effect.Blend, .ColorFormat = format_});
    }
}

void SpriteBatch::DrawGeometry(RenderPass& pass, std::size_t first, std::size_t count) const {
    if (first > sprite_count_ || count > sprite_count_ - first)
        log::Fatal("Sprite range exceeds the last upload");
    if (!count)
        return;
    pass.BindIndexBuffer(*index_buffer_);
    while (count) {
        const auto offset = static_cast<std::uint32_t>(first % max_sprites);
        const auto n = std::min<std::size_t>(count, max_sprites - offset);
        pass.BindVertexBuffer(*vertex_buffers_[first / max_sprites]);
        pass.DrawIndexed(static_cast<std::uint32_t>(n) * 6, offset * 6);
        first += n;
        count -= n;
    }
}

void SpriteBatch::Draw(CommandBuffer& commands, RenderPass& pass, bool encode_srgb,
                       const GraphicsPipeline& sprites, const Sampler& sampler,
                       const Texture& white_texture) const {
    if (draws_.empty()) {
        return;
    }
    pass.BindIndexBuffer(*index_buffer_);
    const GraphicsPipeline* bound = nullptr;
    for (const auto& draw : draws_) {
        const auto* pipeline = draw.Effect.Fragment
                                   ? pipelines_.at({draw.Effect.Fragment, draw.Effect.Blend}).get()
                                   : &sprites;
        if (pipeline != bound) {
            pass.BindGraphicsPipeline(*pipeline);
            bound = pipeline;
        }
        if (draw.FirstIndex == 0) {
            pass.BindVertexBuffer(*vertex_buffers_[draw.Buffer]);
        }
        if (draw.Effect.Fragment) {
            const auto& params = draw.Effect.Parameters;
            struct QuadUniform {
                std::uint32_t EncodeSRGB;
                float X, Y, Z;
                glm::vec4 Extra;
            };
            const QuadUniform uniform{encode_srgb, params.x, params.y, params.z,
                                      draw.Effect.ExtraParameters};
            commands.PushFragmentUniformData(0, std::as_bytes(std::span{&uniform, 1}));
            pass.DrawIndexed(draw.IndexCount, draw.FirstIndex);
            continue;
        }
        // Bind every declared slot, including unused ones and solid-color sprites.
        const auto binding = [&](std::size_t slot) -> TextureBinding {
            const auto* texture = draw.Textures[slot];
            return {texture ? *texture : white_texture, sampler};
        };
        const auto bindings = [&]<std::size_t... slots>(std::index_sequence<slots...>) {
            return std::array{binding(slots)...};
        }(std::make_index_sequence<texture_slots>{});
        pass.BindFragmentSamplers(0, bindings);
        pass.DrawIndexed(draw.IndexCount, draw.FirstIndex);
    }
}

} // namespace slop
