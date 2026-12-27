#pragma once

#include "engine/rhi/texture.h"

struct SDL_GPUTexture;

namespace slop {

class SDLDevice;

class SDLTexture final : public Texture {
public:
    SDLTexture(SDLDevice& device, TextureDesc desc);
    ~SDLTexture() override;

    SDLTexture(const SDLTexture&) = delete;
    SDLTexture& operator=(const SDLTexture&) = delete;

    [[nodiscard]] std::uint32_t GetWidth() const override { return desc_.Width; }
    [[nodiscard]] std::uint32_t GetHeight() const override { return desc_.Height; }
    [[nodiscard]] TextureFormat GetFormat() const override { return desc_.Format; }
    [[nodiscard]] TextureUsage GetUsage() const override { return desc_.Usage; }
    [[nodiscard]] bool HasMipmaps() const { return desc_.GenerateMipmaps; }
    [[nodiscard]] SDL_GPUTexture* GetNativeTexture() const { return texture_; }

    [[nodiscard]] const SDLDevice& GetDevice() const { return device_; }

private:
    SDLDevice& device_;
    TextureDesc desc_;
    SDL_GPUTexture* texture_ = nullptr;
};

} // namespace slop
