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
    [[nodiscard]] glm::ivec2 GetDrawableSize() const;
    [[nodiscard]] SDL_Window* GetNativeWindow() const { return window_; }

private:
    friend class SDLInput;
#ifdef SLOP_DEBUG_OVERLAY
    friend class DebugOverlay;
    class DebugOverlay* overlay_ = nullptr;
#endif
    // Keep button transitions until SDLInput samples this frame, including quick taps.
    std::vector<SDL_Event> input_events_;
    SDL_Window* window_ = nullptr;
    int width_;
    int height_;
    bool should_close_ = false;
};

} // namespace slop
