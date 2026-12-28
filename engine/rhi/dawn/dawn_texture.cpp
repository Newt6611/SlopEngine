#include "engine/rhi/dawn/dawn_texture.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_device.h"

namespace slop {

DawnTexture::DawnTexture(const wgpu::Device& device, TextureDesc desc)
    : device_(device), desc_(desc) {
    if (!IsRGBA8(desc.Format) || desc.Usage != TextureUsageFlags::SAMPLED || desc.GenerateMipmaps)
        log::Fatal("Dawn currently supports only sampled RGBA8 textures without mipmaps");
    wgpu::Limits limits{};
    if (!desc.Width || !desc.Height || !device.GetLimits(&limits) ||
        desc.Width > limits.maxTextureDimension2D || desc.Height > limits.maxTextureDimension2D)
        log::Fatal("Invalid Dawn texture dimensions: {}x{}", desc.Width, desc.Height);

    wgpu::TextureDescriptor native{};
    native.size = {desc.Width, desc.Height, 1};
    native.format = desc.Format == TextureFormat::RGBA8_SRGB ? wgpu::TextureFormat::RGBA8UnormSrgb
                                                             : wgpu::TextureFormat::RGBA8Unorm;
    native.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst |
                   wgpu::TextureUsage::CopySrc;
    texture_ = device.CreateTexture(&native);
    if (!texture_)
        log::Fatal("Dawn texture creation failed");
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
