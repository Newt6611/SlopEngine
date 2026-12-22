#include "engine/rhi/sdl_texture.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_texture_format.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLTexture::SDLTexture(SDLDevice& device, TextureDesc desc) : device_(device), desc_(desc) {
    if (desc.Width == 0 || desc.Height == 0) {
        log::Fatal("Texture dimensions must be positive");
    }

    SDL_GPUTextureCreateInfo info{};
    info.format = ToSDLTextureFormat(desc.Format);
    info.type = SDL_GPU_TEXTURETYPE_2D;
    if (desc.Format == TextureFormat::DEPTH16_UNORM &&
        desc.Usage == TextureUsage::DEPTH_STENCIL_TARGET) {
        info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    } else if (desc.Format == TextureFormat::RGBA8_UNORM &&
               desc.Usage == TextureUsage::COLOR_TARGET) {
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    } else if (desc.Format == TextureFormat::RGBA8_UNORM && desc.Usage == TextureUsage::SAMPLED) {
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    } else {
        log::Fatal("Incompatible texture format and usage");
    }
    info.width = desc.Width;
    info.height = desc.Height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;

    texture_ = SDL_CreateGPUTexture(device_.GetNativeDevice(), &info);
    if (!texture_) {
        log::Fatal("Texture creation failed: {}", SDL_GetError());
    }
}

SDLTexture::~SDLTexture() { SDL_ReleaseGPUTexture(device_.GetNativeDevice(), texture_); }

} // namespace slop
