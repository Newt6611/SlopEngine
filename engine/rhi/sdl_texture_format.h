#pragma once

#include "engine/rhi/texture.h"

#include <SDL3/SDL_gpu.h>

#include <stdexcept>

namespace slop {

[[nodiscard]] inline SDL_GPUTextureFormat to_sdl_texture_format(TextureFormat format) {
    switch (format) {
    case TextureFormat::DEPTH16_UNORM:
        return SDL_GPU_TEXTUREFORMAT_D16_UNORM;
    case TextureFormat::RGBA8_UNORM:
        return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    }
    throw std::invalid_argument("Unsupported texture format");
}

} // namespace slop
