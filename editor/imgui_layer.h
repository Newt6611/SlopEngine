#pragma once

#include <array>
#include <string>

namespace slop {
class SDLCommandBuffer;
class SDLSwapchain;
struct RenderStats;
} // namespace slop

namespace editor {
class ImGuiLayer {
public:
    explicit ImGuiLayer(const slop::SDLSwapchain& swapchain);
    ~ImGuiLayer();
    ImGuiLayer(const ImGuiLayer&) = delete;
    ImGuiLayer& operator=(const ImGuiLayer&) = delete;

    void BeginFrame();
    void DockSpace(bool reset);
    void PerformancePanel(const slop::RenderStats& stats);
    void Render(slop::SDLCommandBuffer& commands);

    bool ShowPerformance = true;

private:
    std::string ini_;
    std::array<float, 120> times_{};
    int next_ = 0;
    int count_ = 0;
};
} // namespace editor
