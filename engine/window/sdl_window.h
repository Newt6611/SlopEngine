#pragma once

#include "engine/window/window.h"

struct SDL_Window;

namespace slop {

class SDLWindow final : public Window {
public:
    explicit SDLWindow(const window_config& config);
    ~SDLWindow() override;

    SDLWindow(const SDLWindow&) = delete;
    SDLWindow& operator=(const SDLWindow&) = delete;

    void poll_events() override;
    [[nodiscard]] bool should_close() const override;
    [[nodiscard]] int get_width() const override;
    [[nodiscard]] int get_height() const override;
    [[nodiscard]] SDL_Window* get_native_window() const { return window_; }

private:
    SDL_Window* window_ = nullptr;
    int width_;
    int height_;
    bool should_close_ = false;
};

} // namespace slop
