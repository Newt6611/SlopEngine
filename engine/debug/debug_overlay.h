#pragma once

#include <array>

union SDL_Event;

namespace slop {

class CommandBuffer;
class SDLWindow;
class SDLSwapchain;
struct RenderStats;

class DebugOverlay final {
public:
    explicit DebugOverlay(const SDLSwapchain& swapchain);
    ~DebugOverlay();
    DebugOverlay(const DebugOverlay&) = delete;
    DebugOverlay& operator=(const DebugOverlay&) = delete;

    void ProcessEvent(const SDL_Event& event);
    void BeginFrame();
    void Render(CommandBuffer& commands, const RenderStats& previous);
    [[nodiscard]] bool CapturesMouse() const;
    [[nodiscard]] bool CapturesKeyboard() const;

private:
    void PerformancePanel(const RenderStats& stats);
    SDLWindow& window_;
    bool visible_ = true;
    bool frame_open_ = false;
    std::array<float, 120> times_{};
    int next_ = 0;
    int count_ = 0;
};

} // namespace slop
