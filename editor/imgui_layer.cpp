#include "imgui_layer.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_device.h"
#include "engine/rhi/dawn/dawn_swapchain.h"
#include "engine/rhi/dawn/dawn_texture.h"

#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_wgpu.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <ImGuizmo.h>

#include <algorithm>

namespace editor {
using namespace slop;

ImGuiLayer::ImGuiLayer(SDL_Window* window, const Swapchain& target) {
    const auto& swapchain = dynamic_cast<const DawnSwapchain&>(target);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    if (char* directory = SDL_GetPrefPath("Slop", "Editor")) {
        ini_ = std::string(directory) + "layout.ini";
        SDL_free(directory);
    }
    io.IniFilename = ini_.empty() ? nullptr : ini_.c_str();
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    auto& style = ImGui::GetStyle();
    style.FontSizeBase = 15.f;
    style.WindowRounding = 4.f;
    style.FrameRounding = 4.f;
    style.FramePadding = {7, 5};
    style.ItemSpacing = {8, 7};
    style.WindowMinSize = {180, 100};
    style.Colors[ImGuiCol_Header] = {0.14f, 0.26f, 0.26f, 1.f};
    style.Colors[ImGuiCol_Tab] = {0.12f, 0.15f, 0.20f, 1.f};
    style.Colors[ImGuiCol_TabSelected] = {0.09f, 0.35f, 0.32f, 1.f};
    style.Colors[ImGuiCol_TabSelectedOverline] = {0.34f, 0.84f, 0.70f, 1.f};
    style.Colors[ImGuiCol_Button] = {0.11f, 0.33f, 0.31f, 1.f};
    style.Colors[ImGuiCol_ButtonHovered] = {0.13f, 0.45f, 0.41f, 1.f};
    style.Colors[ImGuiCol_CheckMark] = {0.34f, 0.84f, 0.70f, 1.f};
    style.WindowPadding = {12, 10};
    style.Colors[ImGuiCol_WindowBg] = {0.07f, 0.09f, 0.13f, 1.f};
    style.Colors[ImGuiCol_PlotLines] = {0.16f, 0.88f, 0.75f, 1.f};
    style.Colors[ImGuiCol_TitleBg] = {0.04f, 0.12f, 0.18f, 0.96f};
    style.Colors[ImGuiCol_TitleBgActive] = {0.05f, 0.22f, 0.26f, 1.f};

    // ImGui's WebGPU shader handles sRGB swapchain conversion.
    ImGui_ImplWGPU_InitInfo info;
    info.Device = swapchain.GetDevice().Get();
    info.RenderTargetFormat = static_cast<WGPUTextureFormat>(swapchain.GetFormat());
    if (!ImGui_ImplSDL3_InitForOther(window)) {
        ImGui::DestroyContext();
        log::Fatal("ImGui SDL3 initialization failed: {}", SDL_GetError());
    }
    if (!ImGui_ImplWGPU_Init(&info)) {
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        log::Fatal("ImGui WebGPU initialization failed");
    }
}

ImGuiLayer::~ImGuiLayer() {
    ImGui_ImplWGPU_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
}

ImTextureID ImGuiLayer::PreviewImage(const Texture& texture) {
    // ImGui expects display colors and applies its own gamma correction.
    const auto& view = dynamic_cast<const DawnTexture&>(texture).GetUnormView();
    if (!view)
        log::Fatal("Expected a sampled sRGB preview target");
    return reinterpret_cast<ImTextureID>(view.Get());
}

void ImGuiLayer::BeginFrame() {
    const auto& io = ImGui::GetIO();
    ImGui_ImplWGPU_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();
    if (ImGui::IsKeyPressed(ImGuiKey_F3, false))
        ShowPerformance = !ShowPerformance;

    // SDL measures wall time, independent of the game's simulation delta clamp.
    times_[next_] = io.DeltaTime * 1000.f;
    next_ = (next_ + 1) % int(times_.size());
    count_ = std::min(count_ + 1, int(times_.size()));
}

void ImGuiLayer::DockSpace(bool reset) {
    const auto id = ImGui::GetID("SlopDocuments");
    if (reset || !ImGui::DockBuilderGetNode(id)) {
        ImGui::DockBuilderRemoveNode(id);
        ImGui::DockBuilderAddNode(id, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(id, ImGui::GetMainViewport()->WorkSize);
        ImGuiID preview, inspector, performance, left, assets;
        ImGui::DockBuilderSplitNode(id, ImGuiDir_Right, 0.27f, &inspector, &preview);
        ImGui::DockBuilderSplitNode(inspector, ImGuiDir_Down, 0.34f, &performance, &inspector);
        ImGui::DockBuilderSplitNode(preview, ImGuiDir_Left, 0.24f, &left, &preview);
        ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.48f, &assets, &left);
        ImGui::DockBuilderDockWindow("Hierarchy", left);
        ImGui::DockBuilderDockWindow("Assets", assets);
        ImGui::DockBuilderDockWindow("Workspace", preview);
        ImGui::DockBuilderDockWindow("Inspector", inspector);
        ImGui::DockBuilderDockWindow("Performance", performance);
        ImGui::DockBuilderFinish(id);
        ShowPerformance = true;
    }
    ImGui::DockSpaceOverViewport(id);
}

void ImGuiLayer::PerformancePanel(const RenderStats& stats) {
    if (!ShowPerformance)
        return;
    const auto& io = ImGui::GetIO();
    if (ImGui::Begin("Performance", &ShowPerformance)) {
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

void ImGuiLayer::Render(CommandBuffer& commands) {
    ImGui::Render();
    auto pass = commands.BeginRenderPass(ColorAttachment{.ClearColor = {0.01f, 0.012f, 0.02f, 1.f}});
    ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), GetDawnRenderPass(*pass));
}
} // namespace editor
