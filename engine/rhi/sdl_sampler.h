#pragma once

#include "engine/rhi/sampler.h"

struct SDL_GPUSampler;

namespace slop {

class SDLDevice;

class SDLSampler final : public Sampler {
public:
    SDLSampler(SDLDevice& device, SamplerDesc desc);
    ~SDLSampler() override;

    SDLSampler(const SDLSampler&) = delete;
    SDLSampler& operator=(const SDLSampler&) = delete;

    [[nodiscard]] SDL_GPUSampler* get_native_sampler() const { return sampler_; }
    [[nodiscard]] const SDLDevice& get_device() const { return device_; }

private:
    SDLDevice& device_;
    SDL_GPUSampler* sampler_ = nullptr;
};

} // namespace slop
