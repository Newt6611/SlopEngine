#include "picking_pass.h"

#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/renderer/render_scene.h"
#include "engine/rhi/device.h"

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
}

void PickingPass::Track(flecs::entity entity, std::size_t first_sprite) {
    // An entity that emitted no sprites owns no pixels.
    if (!entries_.empty() && entries_.back().First == first_sprite)
        entries_.pop_back();
    entries_.push_back({entity.id(), first_sprite});
}

flecs::entity PickingPass::Resolve(const flecs::world& world, std::uint32_t id) const {
    if (!id || id > entries_.size())
        return {};
    const auto entity = entries_[id - 1].Entity;
    return world.is_alive(entity) ? world.entity(entity) : flecs::entity{};
}

const Texture& PickingPass::Render(RenderContext& context, CommandBuffer& commands,
                                   const SpritePass& sprites, const RenderScene& scene,
                                   const Camera& camera, TextureSize size) {
    if (!target_ || target_->GetWidth() != size.Width || target_->GetHeight() != size.Height)
        target_ = context.Device.CreateTexture(
            {size.Width, size.Height, TextureFormat::R32_UINT, TextureUsageFlags::COLOR_TARGET});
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

} // namespace editor
