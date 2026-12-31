#include "engine/rhi/dawn/dawn_texture.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_device.h"

namespace slop {

wgpu::TextureFormat ToDawnTextureFormat(TextureFormat format) {
    switch (format) {
    case TextureFormat::DEPTH16_UNORM:
        return wgpu::TextureFormat::Depth16Unorm;
    case TextureFormat::RGBA8_UNORM:
        return wgpu::TextureFormat::RGBA8Unorm;
    case TextureFormat::RGBA8_SRGB:
        return wgpu::TextureFormat::RGBA8UnormSrgb;
    case TextureFormat::RGBA16_FLOAT:
        return wgpu::TextureFormat::RGBA16Float;
    case TextureFormat::R32_UINT:
        return wgpu::TextureFormat::R32Uint;
    default:
        log::Fatal("Unknown Dawn texture format");
    }
}

DawnTexture::DawnTexture(const wgpu::Device& device, TextureDesc desc)
    : device_(device), desc_(desc) {
    const auto target = IsColorFormat(desc.Format) ? TextureUsageFlags::COLOR_TARGET
                                                   : TextureUsageFlags::DEPTH_STENCIL_TARGET;
    const auto supported = TextureUsageFlags::SAMPLED | target;
    if (!desc.Usage || (desc.Usage & ~supported) || desc.GenerateMipmaps)
        log::Fatal("Invalid Dawn texture usage or unsupported mipmaps");
    wgpu::Limits limits{};
    if (!desc.Width || !desc.Height || device.GetLimits(&limits) != wgpu::Status::Success ||
        desc.Width > limits.maxTextureDimension2D || desc.Height > limits.maxTextureDimension2D)
        log::Fatal("Invalid Dawn texture dimensions: {}x{}", desc.Width, desc.Height);

    wgpu::TextureDescriptor native{};
    native.size = {desc.Width, desc.Height, 1};
    native.format = ToDawnTextureFormat(desc.Format);
    if (IsColorFormat(desc.Format))
        native.usage = wgpu::TextureUsage::CopySrc | wgpu::TextureUsage::CopyDst;
    if (HasUsage(desc.Usage, TextureUsageFlags::SAMPLED))
        native.usage |= wgpu::TextureUsage::TextureBinding;
    if (HasUsage(desc.Usage, target))
        native.usage |= wgpu::TextureUsage::RenderAttachment;
    // Allow consumers to sample the encoded bytes of an sRGB render target.
    constexpr auto unorm = wgpu::TextureFormat::RGBA8Unorm;
    if (desc.Format == TextureFormat::RGBA8_SRGB && HasUsage(desc.Usage, target) &&
        HasUsage(desc.Usage, TextureUsageFlags::SAMPLED)) {
        native.viewFormats = &unorm;
        native.viewFormatCount = 1;
    }
    texture_ = device.CreateTexture(&native);
    if (!texture_)
        log::Fatal("Dawn texture creation failed");
    if (native.viewFormatCount) {
        wgpu::TextureViewDescriptor view{};
        view.format = unorm;
        unorm_view_ = texture_.CreateView(&view);
        if (!unorm_view_)
            log::Fatal("Dawn unorm texture view creation failed");
    }
    view_ = texture_.CreateView();
    if (!view_)
        log::Fatal("Dawn texture view creation failed");
}

DawnSampler::DawnSampler(const wgpu::Device& device, SamplerDesc desc) : device_(device) {
    wgpu::SamplerDescriptor native{};
    native.minFilter = native.magFilter =
        desc.Filter == Filter::LINEAR ? wgpu::FilterMode::Linear : wgpu::FilterMode::Nearest;
    native.addressModeU = native.addressModeV = native.addressModeW =
        desc.AddressMode == AddressMode::REPEAT ? wgpu::AddressMode::Repeat
                                                : wgpu::AddressMode::ClampToEdge;
    sampler_ = device.CreateSampler(&native);
    if (!sampler_)
        log::Fatal("Dawn sampler creation failed");
}

std::unique_ptr<Sampler> DawnDevice::CreateSampler(SamplerDesc desc) {
    return std::make_unique<DawnSampler>(device_, desc);
}

std::unique_ptr<Texture> DawnDevice::CreateTexture(TextureDesc desc) {
    return std::make_unique<DawnTexture>(device_, desc);
}

} // namespace slop
