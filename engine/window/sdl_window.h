#pragma once

#include "engine/window/window.h"

#include <glm/vec2.hpp>
#include <vector>

struct SDL_Window;
union SDL_Event;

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
    [[nodiscard]] glm::ivec2 GetDrawableSize() const override;
    [[nodiscard]] bool IsMinimized() const override;
    [[nodiscard]] std::shared_ptr<void> CreateMetalLayer() override;
#ifdef _WIN32
    [[nodiscard]] Win32Surface GetWin32Surface() const override;
#endif
    [[nodiscard]] SDL_Window* GetNativeWindow() const { return window_; }

private:
    friend class SDLInput;
    // Keep button transitions until SDLInput samples this frame, including quick taps.
    std::vector<SDL_Event> input_events_;
    SDL_Window* window_ = nullptr;
    int width_;
    int height_;
    bool should_close_ = false;
};

} // namespace slop
