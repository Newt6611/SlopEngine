#pragma once

#include <imgui.h>

#include <array>
#include <string>

struct SDL_Window;

namespace slop {
class CommandBuffer;
class Swapchain;
class Texture;
struct RenderStats;
} // namespace slop

namespace editor {
class ImGuiLayer {
public:
    ImGuiLayer(SDL_Window* window, const slop::Swapchain& swapchain);
    ~ImGuiLayer();
    ImGuiLayer(const ImGuiLayer&) = delete;
    ImGuiLayer& operator=(const ImGuiLayer&) = delete;

    static ImTextureID PreviewImage(const slop::Texture& texture);
    void BeginFrame();
    void DockSpace(bool reset);
    void PerformancePanel(const slop::RenderStats& stats);
    void Render(slop::CommandBuffer& commands);

    bool ShowPerformance = true;

private:
    std::string ini_;
    std::array<float, 120> times_{};
    int next_ = 0;
    int count_ = 0;
};
} // namespace editor
