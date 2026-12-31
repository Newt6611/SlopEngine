#include "engine/renderer/post_process_2d.h"

#include "engine/assets/asset_manager.h"
#include "engine/rhi/device.h"

namespace slop {

void PostProcess2D::Init(RenderContext& context, SamplerDesc sampler) {
    scene_pass_.Init(context, format_);
    sampler_ = context.Device.CreateSampler(sampler);
}

std::unique_ptr<GraphicsPipeline> PostProcess2D::CreateEffect(RenderContext& context,
                                                              const std::string& fragment,
                                                              Output output,
                                                              std::uint32_t inputs) const {
    const auto& vertex = context.Assets.LoadShader("fullscreen", ShaderStage::VERTEX);
    const auto& shader = context.Assets.LoadShader(fragment, ShaderStage::FRAGMENT,
                                                   {.UniformBuffers = 1, .Samplers = inputs});
    if (output == Output::TEXTURE) {
        return context.Device.CreateGraphicsPipeline(nullptr, vertex, shader, {},
                                                     {.ColorFormat = format_});
    }
    return context.Device.CreateGraphicsPipeline(
        context.OutputFormat ? nullptr : &context.Swapchain, vertex, shader, {},
        {.ColorFormat = context.OutputFormat});
}

TextureBinding PostProcess2D::PrepareTarget(Device& device, TextureSize size,
                                            std::unique_ptr<Texture>& target) const {
    if (!target || target->GetWidth() != size.Width || target->GetHeight() != size.Height ||
        target->GetFormat() != format_) {
        target = device.CreateTexture({
            .Width = size.Width,
            .Height = size.Height,
            .Format = format_,
            .Usage = TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED,
        });
    }
    return {*target, *sampler_};
}

TextureBinding PostProcess2D::RenderScene(RenderContext& context, RenderFrame& frame,
                                          const slop::RenderScene& scene, const Camera& camera,
                                          Color clear) {
    const auto source = PrepareTarget(context.Device, frame.Size, scene_target_);
    scene_pass_.Render(context, frame.Commands, scene, camera,
                       {.Texture = scene_target_.get(), .ClearColor = clear});
    return source;
}

} // namespace slop
