#include "engine/debug/debug_overlay.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_command_buffer.h"
#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_swapchain.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_sdlgpu3.h>
#include <glm/common.hpp>
#include <glm/gtc/color_space.hpp>
#include <imgui.h>

#include <algorithm>

namespace slop {

DebugOverlay::DebugOverlay(const SDLSwapchain& swapchain) : window_(swapchain.GetWindow()) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    auto& style = ImGui::GetStyle();
    style.FontSizeBase = 15.f;
    style.WindowRounding = 7.f;
    style.WindowPadding = {12, 10};
    style.Colors[ImGuiCol_WindowBg] = {0.07f, 0.09f, 0.13f, 1.f};
    style.Colors[ImGuiCol_PlotLines] = {0.16f, 0.88f, 0.75f, 1.f};
    style.Colors[ImGuiCol_TitleBg] = {0.04f, 0.12f, 0.18f, 0.96f};
    style.Colors[ImGuiCol_TitleBgActive] = {0.05f, 0.22f, 0.26f, 1.f};

    // ImGui's palette is authored in sRGB. Keep alpha linear.
    if (swapchain.EncodesSRGB()) {
        for (auto& color : style.Colors) {
            const auto rgb = glm::convertSRGBToLinear(glm::vec3{color.x, color.y, color.z});
            color = {rgb.r, rgb.g, rgb.b, color.w};
        }
    }

    auto* window = window_.GetNativeWindow();
    ImGui_ImplSDLGPU3_InitInfo info;
    info.Device = swapchain.GetDevice().GetNativeDevice();
    info.ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(info.Device, window);
    if (!ImGui_ImplSDL3_InitForSDLGPU(window)) {
        ImGui::DestroyContext();
        log::Fatal("ImGui SDL3 initialization failed: {}", SDL_GetError());
    }
    if (!ImGui_ImplSDLGPU3_Init(&info)) {
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        log::Fatal("ImGui GPU initialization failed: {}", SDL_GetError());
    }
    window_.overlay_ = this;
}

DebugOverlay::~DebugOverlay() {
    window_.overlay_ = nullptr;
    if (frame_open_)
        ImGui::EndFrame();
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

void DebugOverlay::ProcessEvent(const SDL_Event& event) {
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_F3 &&
        !event.key.repeat)
        visible_ = !visible_;
    ImGui_ImplSDL3_ProcessEvent(&event);
}

void DebugOverlay::BeginFrame() {
    // A minimized window or a skipped render may leave the previous frame open.
    if (frame_open_)
        ImGui::EndFrame();
    auto& io = ImGui::GetIO();
    if (!visible_ || SDL_GetWindowRelativeMouseMode(window_.GetNativeWindow()))
        io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
    else
        io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    frame_open_ = true;

    // SDL measures wall time, independent of the game's simulation delta clamp.
    times_[next_] = io.DeltaTime * 1000.f;
    next_ = (next_ + 1) % int(times_.size());
    count_ = std::min(count_ + 1, int(times_.size()));
}

bool DebugOverlay::CapturesMouse() const { return visible_ && ImGui::GetIO().WantCaptureMouse; }

bool DebugOverlay::CapturesKeyboard() const {
    return visible_ && ImGui::GetIO().WantCaptureKeyboard;
}

void DebugOverlay::PerformancePanel(const RenderStats& stats) {
    const auto& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({io.DisplaySize.x - 14.f, 14.f}, ImGuiCond_Once, {1, 0});
    ImGui::SetNextWindowSize({268.f, 0.f});
    ImGui::SetNextWindowBgAlpha(0.86f);
    if (ImGui::Begin("Performance  [F3]", &visible_,
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize |
                         ImGuiWindowFlags_NoFocusOnAppearing)) {
        ImGui::Text("%.0f FPS", io.Framerate);
        ImGui::SameLine(140.f);
        ImGui::Text("%.2f ms", io.DeltaTime * 1000.f);
        const float peak = *std::max_element(times_.begin(), times_.end());
        ImGui::PlotLines("##FrameTime", times_.data(), count_, next_ % count_, nullptr, 0.f,
                         std::max(20.f, peak * 1.1f), {-1, 48});
        ImGui::SeparatorText("Rendering");
        const auto row = [](const char* label, unsigned long long value) {
            ImGui::TextUnformatted(label);
            ImGui::SameLine(155.f);
            ImGui::Text("%llu", value);
        };
        row("Draw calls", stats.DrawCalls);
        row("Indexed draws", stats.IndexedDrawCalls);
        row("Render passes", stats.RenderPasses);
        row("Triangles", stats.Triangles);
    }
    ImGui::End();
}

void DebugOverlay::Render(CommandBuffer& commands, const RenderStats& previous) {
    if (!frame_open_)
        return;
    if (visible_)
        PerformancePanel(previous);
    ImGui::Render();
    frame_open_ = false;
    auto* data = ImGui::GetDrawData();
    if (!data || !data->TotalVtxCount)
        return;

    // Use a native load pass after game rendering, outside the RHI game counters.
    auto& sdl = dynamic_cast<SDLCommandBuffer&>(commands);
    ImGui_ImplSDLGPU3_PrepareDrawData(data, sdl.command_buffer_);
    SDL_GPUColorTargetInfo target{};
    target.texture = sdl.swapchain_texture_;
    target.load_op = SDL_GPU_LOADOP_LOAD;
    target.store_op = SDL_GPU_STOREOP_STORE;
    auto* pass = SDL_BeginGPURenderPass(sdl.command_buffer_, &target, 1, nullptr);
    if (!pass)
        log::Fatal("Debug overlay render pass failed: {}", SDL_GetError());
    ImGui_ImplSDLGPU3_RenderDrawData(data, sdl.command_buffer_, pass);
    SDL_EndGPURenderPass(pass);
}

} // namespace slop
