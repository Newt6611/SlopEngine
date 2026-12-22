#include "engine/rhi/sdl_texture.h"

#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_texture_format.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <stdexcept>
#include <string>

namespace slop {

SDLTexture::SDLTexture(SDLDevice& device, TextureDesc desc) : device_(device), desc_(desc) {
    if (desc.width == 0 || desc.height == 0) {
        throw std::invalid_argument("Texture dimensions must be positive");
    }

    SDL_GPUTextureCreateInfo info{};
    info.format = to_sdl_texture_format(desc.format);
    info.type = SDL_GPU_TEXTURETYPE_2D;
    if (desc.format == TextureFormat::DEPTH16_UNORM &&
        desc.usage == TextureUsage::DEPTH_STENCIL_TARGET) {
        info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    } else if (desc.format == TextureFormat::RGBA8_UNORM &&
               desc.usage == TextureUsage::COLOR_TARGET) {
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    } else if (desc.format == TextureFormat::RGBA8_UNORM && desc.usage == TextureUsage::SAMPLED) {
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    } else {
        throw std::invalid_argument("Incompatible texture format and usage");
    }
    info.width = desc.width;
    info.height = desc.height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;

    texture_ = SDL_CreateGPUTexture(device_.get_native_device(), &info);
    if (!texture_) {
        throw std::runtime_error(std::string("Texture creation failed: ") + SDL_GetError());
    }
}

SDLTexture::~SDLTexture() { SDL_ReleaseGPUTexture(device_.get_native_device(), texture_); }

} // namespace slop
