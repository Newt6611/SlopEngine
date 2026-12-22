#pragma once

#include "engine/rhi/swapchain.h"

struct SDL_Window;

namespace slop {

class SDLDevice;
class SDLWindow;

class SDLSwapchain final : public Swapchain {
public:
    SDLSwapchain(SDLDevice& device, SDLWindow& window);
    ~SDLSwapchain() override;

    SDLSwapchain(const SDLSwapchain&) = delete;
    SDLSwapchain& operator=(const SDLSwapchain&) = delete;

    [[nodiscard]] SDL_Window* GetNativeWindow() const;

    [[nodiscard]] const SDLDevice& GetDevice() const { return device_; }

private:
    // Both objects must outlive the window claim.
    SDLDevice& device_;
    SDLWindow& window_;
};

} // namespace slop
