#include "picking_pass.h"

#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/core/logger.h"
#include "engine/renderer/render_scene.h"
#include "engine/rhi/device.h"

#include <algorithm>
#include <cstring>

namespace editor {
using namespace slop;

PickingPass::PickingPass(RenderContext& context) {
    const auto& vertex =
        context.Assets.LoadShader("sprite", ShaderStage::VERTEX, {.UniformBuffers = 1});
    const auto& fragment = context.Assets.LoadShader("picking", ShaderStage::FRAGMENT,
                                                     {.UniformBuffers = 1, .Samplers = 1});
    pipeline_ =
        context.Device.CreateGraphicsPipeline(nullptr, vertex, fragment, SpriteBatch::GetLayout(),
                                              {.ColorFormat = TextureFormat::R32_UINT});
    const auto& fullscreen = context.Assets.LoadShader("fullscreen", ShaderStage::VERTEX);
    const auto& outline = context.Assets.LoadShader("outline", ShaderStage::FRAGMENT,
                                                    {.UniformBuffers = 1, .Textures = 1});
    outline_ = context.Device.CreateGraphicsPipeline(nullptr, fullscreen, outline, {},
                                                     {.ColorFormat = TextureFormat::RGBA8_SRGB});
}

void PickingPass::Track(flecs::entity entity, std::size_t first_sprite) {
    // An entity that emitted no sprites owns no pixels.
    if (!entries_.empty() && entries_.back().First == first_sprite)
        entries_.pop_back();
    entries_.push_back({entity.id(), first_sprite});
}

void PickingPass::Outline(CommandBuffer& commands, const Texture& color, flecs::entity selected,
                          int radius) const {
    const auto it = std::ranges::find(entries_, selected.id(), &Entry::Entity);
    if (it == entries_.end())
        return;

    struct OutlineUniform {
        std::uint32_t Id;
        std::int32_t Radius;
    };
    const OutlineUniform data{static_cast<std::uint32_t>(it - entries_.begin() + 1), radius};
    auto pass =
        commands.BeginRenderPass(ColorAttachment{.Texture = &color, .LoadOp = LoadOp::LOAD});
    pass->BindGraphicsPipeline(*outline_);
    pass->BindFragmentTexture(0, *target_);
    commands.PushFragmentUniformData(0, std::as_bytes(std::span{&data, 1}));
    pass->Draw(3);
}

const Texture& PickingPass::Render(RenderContext& context, CommandBuffer& commands,
                                   const SpritePass& sprites, const RenderScene& scene,
                                   const Camera& camera, TextureSize size) {
    if (!target_ || target_->GetWidth() != size.Width || target_->GetHeight() != size.Height)
        target_ = context.Device.CreateTexture(
            {size.Width, size.Height, TextureFormat::R32_UINT,
             TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});
    auto pass =
        commands.BeginRenderPass(ColorAttachment{.Texture = target_.get(), .ClearColor = {}});
    pass->BindGraphicsPipeline(*pipeline_);
    auto view = camera;
    view.SetAspectRatio(pass->GetAspectRatio());
    const auto vp = view.GetViewProjectionMatrix();
    commands.PushVertexUniformData(0, std::as_bytes(std::span{&vp, 1}));

    const auto& items = scene.SpriteItems;
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        const auto end = i + 1 < entries_.size() ? entries_[i + 1].First : items.size();
        for (auto first = entries_[i].First; first < end;) {
            const auto& item = items[first];
            auto next = first + 1;
            // Keep text and particle runs together without reordering overlapping sprites.
            while (next < end && items[next].Texture == item.Texture &&
                   items[next].Effect == item.Effect)
                ++next;
            struct PickingUniform {
                std::uint32_t Id;
                float Aspect, Radius, Border;
                glm::vec4 BorderColor;
            };
            const auto& p = item.Effect.Parameters;
            const PickingUniform uniform{static_cast<std::uint32_t>(i + 1),
                                         item.Effect.Rectangle ? p.x : 0.f, p.y, p.z,
                                         item.Effect.ExtraParameters};
            commands.PushFragmentUniformData(0, std::as_bytes(std::span{&uniform, 1}));
            sprites.DrawRange(*pass, first, next - first, item.Texture, scene.SpriteFilter);
            first = next;
        }
    }
    return *target_;
}

void PickingPass::CopyPixel(Device& device, CommandBuffer& commands, glm::uvec2 pixel) {
    clicked_entries_.swap(entries_);
    readback_ =
        device.CreateBuffer({.Size = sizeof(std::uint32_t),
                             .Usage = BufferUsageFlags::MAP_READ | BufferUsageFlags::COPY_DST});
    auto copy = commands.BeginCopyPass();
    copy->CopyTextureToBuffer(*target_, pixel.x, pixel.y, *readback_);
}

void PickingPass::AfterSubmit() {
    if (readback_ && readback_->GetMapState() == MapState::UNMAPPED)
        readback_->MapAsync();
}

std::optional<flecs::entity> PickingPass::Poll(const flecs::world& world) {
    if (!readback_)
        return std::nullopt;
    const auto state = readback_->GetMapState();
    if (state == MapState::FAILED) {
        log::Error("Failed to read the viewport picking ID");
        Cancel();
        return std::nullopt;
    }
    if (state != MapState::MAPPED)
        return std::nullopt;

    std::uint32_t id;
    std::memcpy(&id, readback_->GetMappedRange().data(), sizeof(id));
    readback_->Unmap();
    readback_.reset();
    if (!id || id > clicked_entries_.size())
        return flecs::entity{};
    const auto entity = clicked_entries_[id - 1].Entity;
    return world.is_alive(entity) ? world.entity(entity) : flecs::entity{};
}

} // namespace editor
