#include "engine/rhi/sdl_sampler.h"

#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <stdexcept>
#include <string>

namespace slop {

SDLSampler::SDLSampler(SDLDevice& device, SamplerDesc desc) : device_(device) {
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter =
        desc.filter == Filter::NEAREST ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
    info.mag_filter = info.min_filter;
    info.address_mode_u = desc.address_mode == AddressMode::REPEAT
                              ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT
                              : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_v = info.address_mode_u;
    sampler_ = SDL_CreateGPUSampler(device_.get_native_device(), &info);
    if (!sampler_) {
        throw std::runtime_error(std::string("Sampler creation failed: ") + SDL_GetError());
    }
}

SDLSampler::~SDLSampler() { SDL_ReleaseGPUSampler(device_.get_native_device(), sampler_); }

} // namespace slop
