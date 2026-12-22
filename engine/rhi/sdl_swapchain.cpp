#include "engine/rhi/sdl_swapchain.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLSwapchain::SDLSwapchain(SDLDevice& device, SDLWindow& window)
    : device_(device), window_(window) {
    if (!SDL_ClaimWindowForGPUDevice(device_.GetNativeDevice(), window_.GetNativeWindow())) {
        log::Fatal("GPU window claim failed: {}", SDL_GetError());
    }
}

SDLSwapchain::~SDLSwapchain() {
    SDL_ReleaseWindowFromGPUDevice(device_.GetNativeDevice(), window_.GetNativeWindow());
}

SDL_Window* SDLSwapchain::GetNativeWindow() const { return window_.GetNativeWindow(); }

} // namespace slop
