#include "engine/rhi/sdl_swapchain.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"
#include "engine/window/sdl_window_handle.h"
#include "engine/window/window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLSwapchain::SDLSwapchain(SDLDevice& device, Window& window) : device_(device) {
    const auto* provider = dynamic_cast<const SDLHandleProvider*>(&window);
    window_ = provider ? provider->GetNativeWindow() : nullptr;
    if (!window_)
        log::Fatal("SDL GPU requires an SDL window handle");
    auto* gpu = device_.GetNativeDevice();
    if (!SDL_ClaimWindowForGPUDevice(gpu, window_)) {
        log::Fatal("GPU window claim failed: {}", SDL_GetError());
    }

    // SDL's default SDR swapchain expects already encoded RGB.
    constexpr auto linear = SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR;
    if (SDL_WindowSupportsGPUSwapchainComposition(gpu, window_, linear)) {
        encodes_srgb_ =
            SDL_SetGPUSwapchainParameters(gpu, window_, linear, SDL_GPU_PRESENTMODE_VSYNC);
        if (!encodes_srgb_) {
            log::Warn("Cannot enable sRGB swapchain: {}", SDL_GetError());
            if (!SDL_SetGPUSwapchainParameters(gpu, window_, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                               SDL_GPU_PRESENTMODE_VSYNC)) {
                SDL_ReleaseWindowFromGPUDevice(gpu, window_);
                log::Fatal("Cannot restore SDR swapchain: {}", SDL_GetError());
            }
        }
    }
}

SDLSwapchain::~SDLSwapchain() {
    SDL_ReleaseWindowFromGPUDevice(device_.GetNativeDevice(), window_);
}

SDL_Window* SDLSwapchain::GetNativeWindow() const { return window_; }

} // namespace slop
