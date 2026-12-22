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

    [[nodiscard]] std::uint32_t get_width() const override { return desc_.width; }
    [[nodiscard]] std::uint32_t get_height() const override { return desc_.height; }
    [[nodiscard]] TextureFormat get_format() const override { return desc_.format; }
    [[nodiscard]] TextureUsage get_usage() const override { return desc_.usage; }
    [[nodiscard]] SDL_GPUTexture* get_native_texture() const { return texture_; }

    [[nodiscard]] const SDLDevice& get_device() const { return device_; }

private:
    SDLDevice& device_;
    TextureDesc desc_;
    SDL_GPUTexture* texture_ = nullptr;
};

} // namespace slop
