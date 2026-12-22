#pragma once

#include "engine/window/window.h"

struct SDL_Window;

namespace slop {

class SDLWindow final : public Window {
public:
    explicit SDLWindow(const WindowConfig& config);
    ~SDLWindow() override;

    SDLWindow(const SDLWindow&) = delete;
    SDLWindow& operator=(const SDLWindow&) = delete;

    void PollEvents() override;
    [[nodiscard]] bool ShouldClose() const override;
    [[nodiscard]] int GetWidth() const override;
    [[nodiscard]] int GetHeight() const override;
    [[nodiscard]] SDL_Window* GetNativeWindow() const { return window_; }

private:
    SDL_Window* window_ = nullptr;
    int width_;
    int height_;
    bool should_close_ = false;
};

} // namespace slop
