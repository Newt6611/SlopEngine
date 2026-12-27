#include "engine/rhi/sdl_sampler.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLSampler::SDLSampler(SDLDevice& device, SamplerDesc desc) : device_(device) {
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter =
        desc.Filter == Filter::NEAREST ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
    info.mag_filter = info.min_filter;
    if (desc.Filter == Filter::LINEAR) {
        info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        info.max_lod = 32.f;
    }
    info.address_mode_u = desc.AddressMode == AddressMode::REPEAT
                              ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT
                              : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_v = info.address_mode_u;
    sampler_ = SDL_CreateGPUSampler(device_.GetNativeDevice(), &info);
    if (!sampler_) {
        log::Fatal("Sampler creation failed: {}", SDL_GetError());
    }
}

SDLSampler::~SDLSampler() { SDL_ReleaseGPUSampler(device_.GetNativeDevice(), sampler_); }

} // namespace slop
