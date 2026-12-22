#include "engine/rhi/sdl_swapchain.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLSwapchain::SDLSwapchain(SDLDevice& device, SDLWindow& window)
    : device_(device), window_(window) {
    if (!SDL_ClaimWindowForGPUDevice(device_.get_native_device(), window_.get_native_window())) {
        log::fatal("GPU window claim failed: {}", SDL_GetError());
    }
}

SDLSwapchain::~SDLSwapchain() {
    SDL_ReleaseWindowFromGPUDevice(device_.get_native_device(), window_.get_native_window());
}

SDL_Window* SDLSwapchain::get_native_window() const { return window_.get_native_window(); }

} // namespace slop
