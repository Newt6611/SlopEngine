#include "engine/rhi/sdl_swapchain.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLSwapchain::SDLSwapchain(SDLDevice& device, SDLWindow& window)
    : device_(device), window_(window) {
    auto* gpu = device_.GetNativeDevice();
    auto* native_window = window_.GetNativeWindow();
    if (!SDL_ClaimWindowForGPUDevice(gpu, native_window)) {
        log::Fatal("GPU window claim failed: {}", SDL_GetError());
    }

    // SDL's default SDR swapchain expects already encoded RGB.
    constexpr auto linear = SDL_GPU_SWAPCHAINCOMPOSITION_SDR_LINEAR;
    if (SDL_WindowSupportsGPUSwapchainComposition(gpu, native_window, linear)) {
        encodes_srgb_ =
            SDL_SetGPUSwapchainParameters(gpu, native_window, linear, SDL_GPU_PRESENTMODE_VSYNC);
        if (!encodes_srgb_) {
            log::Warn("Cannot enable sRGB swapchain: {}", SDL_GetError());
            if (!SDL_SetGPUSwapchainParameters(gpu, native_window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR,
                                               SDL_GPU_PRESENTMODE_VSYNC)) {
                SDL_ReleaseWindowFromGPUDevice(gpu, native_window);
                log::Fatal("Cannot restore SDR swapchain: {}", SDL_GetError());
            }
        }
    }
}

SDLSwapchain::~SDLSwapchain() {
    SDL_ReleaseWindowFromGPUDevice(device_.GetNativeDevice(), window_.GetNativeWindow());
}

SDL_Window* SDLSwapchain::GetNativeWindow() const { return window_.GetNativeWindow(); }

} // namespace slop
