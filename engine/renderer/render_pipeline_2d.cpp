#include "engine/renderer/render_pipeline_2d.h"

#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"

#include <glm/gtc/color_space.hpp>

#include <array>
#include <cstdint>

namespace slop {

void RenderPipeline2D::Init(RenderContext& context) {
    const auto& vertex =
        context.Assets.LoadShader("sprite", ShaderStage::VERTEX, {.UniformBuffers = 1});
    const auto& fragment = context.Assets.LoadShader("sprite", ShaderStage::FRAGMENT,
                                                     {.UniformBuffers = 1, .Samplers = 1});
    pipeline_ = context.Device.CreateGraphicsPipeline(&context.Swapchain, vertex, fragment,
                                                      SpriteBatch::GetLayout(),
                                                      {.BlendMode = BlendMode::STRAIGHT_ALPHA});
    batch_.Init(context);
    sampler_ = context.Device.CreateSampler(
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

    const glm::vec3 background{0.06f, 0.08f, 0.16f};
    const auto clear =
        context.Swapchain.EncodesSRGB() ? glm::convertSRGBToLinear(background) : background;
    background_.ClearColor = {clear.r, clear.g, clear.b, 1.0f};
}

void RenderPipeline2D::Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                              const Camera& camera) {
    batch_.Upload(context, frame.Commands, scene.Sprites);
    auto pass = frame.Commands.BeginRenderPass(background_);
    if (scene.Sprites.empty()) {
        return;
    }
    pass->BindGraphicsPipeline(*pipeline_);
    const auto* texture = scene.Sprites.front().Texture;
    const TextureBinding binding{texture ? *texture : *white_texture_, *sampler_};
    pass->BindFragmentSamplers(0, std::span{&binding, 1});
    const std::uint32_t encode_srgb = !context.Swapchain.EncodesSRGB();
    frame.Commands.PushFragmentUniformData(0, std::as_bytes(std::span{&encode_srgb, 1}));
    auto view = camera;
    view.SetAspectRatio(pass->GetAspectRatio());
    const auto view_projection = view.GetViewProjectionMatrix();
    frame.Commands.PushVertexUniformData(0, std::as_bytes(std::span{&view_projection, 1}));
    batch_.Draw(*pass);
}

} // namespace slop
