#include "engine/rhi/sdl_texture.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_texture_format.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <algorithm>
#include <bit>

namespace slop {

SDLTexture::SDLTexture(SDLDevice& device, TextureDesc desc) : device_(device), desc_(desc) {
    if (desc.Width == 0 || desc.Height == 0) {
        log::Fatal("Texture dimensions must be positive");
    }

    SDL_GPUTextureCreateInfo info{};
    info.format = ToSDLTextureFormat(desc.Format);
    info.type = SDL_GPU_TEXTURETYPE_2D;
    const auto target = IsColorFormat(desc.Format) ? TextureUsageFlags::COLOR_TARGET
                                                   : TextureUsageFlags::DEPTH_STENCIL_TARGET;
    const auto allowed = target | TextureUsageFlags::SAMPLED;
    if (desc.Usage == TextureUsageFlags::NONE || (desc.Usage & allowed) != desc.Usage) {
        log::Fatal("Incompatible texture format and usage");
    }

    if (desc.GenerateMipmaps &&
        (!IsRGBA8(desc.Format) || !HasUsage(desc.Usage, TextureUsageFlags::SAMPLED)))
        log::Fatal("Automatic mipmaps require a sampled RGBA8 texture");
    info.num_levels = desc.GenerateMipmaps ? std::bit_width(std::max(desc.Width, desc.Height)) : 1u;
    desc_.GenerateMipmaps = info.num_levels > 1;

    if (HasUsage(desc.Usage, TextureUsageFlags::DEPTH_STENCIL_TARGET)) {
        info.usage |= SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    }
    // SDL renders into each smaller mip level when generating the chain.
    if (desc_.GenerateMipmaps || HasUsage(desc.Usage, TextureUsageFlags::COLOR_TARGET)) {
        info.usage |= SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    }
    if (HasUsage(desc.Usage, TextureUsageFlags::SAMPLED)) {
        info.usage |= SDL_GPU_TEXTUREUSAGE_SAMPLER;
    }
    if (!SDL_GPUTextureSupportsFormat(device_.GetNativeDevice(), info.format, info.type,
                                      info.usage)) {
        log::Fatal("GPU does not support the requested texture format and usage");
    }

    info.width = desc.Width;
    info.height = desc.Height;
    info.layer_count_or_depth = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;

    texture_ = SDL_CreateGPUTexture(device_.GetNativeDevice(), &info);
    if (!texture_) {
        log::Fatal("Texture creation failed: {}", SDL_GetError());
    }
}

SDLTexture::~SDLTexture() { SDL_ReleaseGPUTexture(device_.GetNativeDevice(), texture_); }

} // namespace slop
