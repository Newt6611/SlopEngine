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

    [[nodiscard]] bool EncodesSRGB() const override { return encodes_srgb_; }
    [[nodiscard]] SDL_Window* GetNativeWindow() const;
    [[nodiscard]] SDLWindow& GetWindow() const { return window_; }

    [[nodiscard]] const SDLDevice& GetDevice() const { return device_; }

private:
    // Both objects must outlive the window claim.
    SDLDevice& device_;
    SDLWindow& window_;
    bool encodes_srgb_ = false;
};

} // namespace slop
