#include "engine/renderer/sprite_pass.h"

#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"

#include <array>
#include <cstdint>

namespace slop {

void SpritePass::Init(RenderContext& context, std::optional<TextureFormat> color_format) {
    const auto& vertex =
        context.Assets.LoadShader("sprite", ShaderStage::VERTEX, {.UniformBuffers = 1});
    const auto& fragment =
        context.Assets.LoadShader("sprite", ShaderStage::FRAGMENT,
                                  {.UniformBuffers = 1, .Samplers = SpriteBatch::texture_slots});
    pipeline_ = context.Device.CreateGraphicsPipeline(
        color_format ? nullptr : &context.Swapchain, vertex, fragment, SpriteBatch::GetLayout(),
        {.BlendMode = BlendMode::STRAIGHT_ALPHA, .ColorFormat = color_format});
    sprite_batch_.Init(context, color_format);
    linear_ = context.Device.CreateSampler(
        {.Filter = Filter::LINEAR, .AddressMode = AddressMode::CLAMP_TO_EDGE});
    nearest_ = context.Device.CreateSampler(
        {.Filter = Filter::NEAREST, .AddressMode = AddressMode::CLAMP_TO_EDGE});
    white_texture_ = context.Device.CreateTexture({
        .Width = 1,
        .Height = 1,
        .Format = TextureFormat::RGBA8_SRGB,
        .Usage = TextureUsageFlags::SAMPLED,
    });
    constexpr std::array<std::uint8_t, 4> white_pixel{255, 255, 255, 255};
    UploadBatch upload;
    upload.Add(std::as_bytes(std::span{white_pixel}), *white_texture_);
    upload.Submit(context.Device);
}

void SpritePass::Render(RenderContext& context, CommandBuffer& commands, const RenderScene& scene,
                        const Camera& camera, const ColorAttachment& target) {
    sprite_batch_.Upload(context, commands, scene.SpriteItems);
    auto pass = commands.BeginRenderPass(target);
    if (scene.SpriteItems.empty()) {
        return;
    }
    // Keep intermediate colors linear. Only an SDR swapchain may need manual encoding.
    const std::uint32_t encode_srgb = !target.Texture && !context.Swapchain.EncodesSRGB();
    commands.PushFragmentUniformData(0, std::as_bytes(std::span{&encode_srgb, 1}));
    auto view = camera;
    view.SetAspectRatio(pass->GetAspectRatio());
    const auto view_projection = view.GetViewProjectionMatrix();
    commands.PushVertexUniformData(0, std::as_bytes(std::span{&view_projection, 1}));
    const auto& sampler = scene.SpriteFilter == Filter::LINEAR ? linear_ : nearest_;
    sprite_batch_.Draw(commands, *pass, encode_srgb, *pipeline_, *sampler, *white_texture_);
}

void SpritePass::DrawRange(RenderPass& pass, std::size_t first, std::size_t count,
                           const Texture* image, Filter filter) const {
    const auto& sampler = filter == Filter::LINEAR ? linear_ : nearest_;
    const TextureBinding binding{image ? *image : *white_texture_, *sampler};
    pass.BindFragmentSamplers(0, std::span{&binding, 1});
    sprite_batch_.DrawGeometry(pass, first, count);
}

} // namespace slop
