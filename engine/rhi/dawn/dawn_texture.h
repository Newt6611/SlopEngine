#pragma once

#include "engine/rhi/sampler.h"
#include "engine/rhi/texture.h"

#include <webgpu/webgpu_cpp.h>

namespace slop {

[[nodiscard]] wgpu::TextureFormat ToDawnTextureFormat(TextureFormat format);

class DawnTexture final : public Texture {
public:
    DawnTexture(const wgpu::Device& device, TextureDesc desc);

    std::uint32_t GetWidth() const override { return desc_.Width; }
    std::uint32_t GetHeight() const override { return desc_.Height; }
    TextureFormat GetFormat() const override { return desc_.Format; }
    TextureUsage GetUsage() const override { return desc_.Usage; }

    const wgpu::Device& GetDevice() const { return device_; }
    const wgpu::TextureView& GetView() const { return view_; }
    const wgpu::TextureView& GetUnormView() const { return unorm_view_; }
    const wgpu::Texture& GetNativeTexture() const { return texture_; }

private:
    const wgpu::Device& device_;
    TextureDesc desc_;
    wgpu::Texture texture_;
    wgpu::TextureView view_;
    wgpu::TextureView unorm_view_;
};

class DawnSampler final : public Sampler {
public:
    DawnSampler(const wgpu::Device& device, SamplerDesc desc);
    const wgpu::Device& GetDevice() const { return device_; }
    const wgpu::Sampler& GetNativeSampler() const { return sampler_; }

private:
    const wgpu::Device& device_;
    wgpu::Sampler sampler_;
};

} // namespace slop
