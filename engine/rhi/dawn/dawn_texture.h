#pragma once

#include "engine/rhi/texture.h"

#include <webgpu/webgpu_cpp.h>

namespace slop {

class DawnTexture final : public Texture {
public:
    DawnTexture(const wgpu::Device& device, TextureDesc desc);

    std::uint32_t GetWidth() const override { return desc_.Width; }
    std::uint32_t GetHeight() const override { return desc_.Height; }
    TextureFormat GetFormat() const override { return desc_.Format; }
    TextureUsage GetUsage() const override { return desc_.Usage; }

    const wgpu::Device& GetDevice() const { return device_; }
    const wgpu::Texture& GetNativeTexture() const { return texture_; }

private:
    const wgpu::Device& device_;
    TextureDesc desc_;
    wgpu::Texture texture_;
};

} // namespace slop
