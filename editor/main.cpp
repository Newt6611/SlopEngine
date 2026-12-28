#include "imgui_layer.h"
#include "particle_editor.h"

#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/rhi/sdl_command_buffer.h"
#include "engine/rhi/sdl_device.h"
#include "engine/rhi/sdl_swapchain.h"
#include "engine/serialization/particle_serializer.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <backends/imgui_impl_sdl3.h>
#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <filesystem>
#include <string>

namespace {
using namespace slop;
using namespace editor;

struct Workspace {
    ParticleEditor& document;
    std::string path;
    std::string typed_path;
    std::string error;
    bool quit = false;

    void Open(const std::string& file) {
        document.SetParticle(LoadParticle2D(file));
        path = file;
    }

    void Save(const std::string& file) {
        SaveParticle2D(file, document.Particle);
        path = file;
        document.Dirty = false;
    }

    void FileDialog(bool save) {
        const char* title = save ? "Save particle as" : "Open particle";
        if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            return;
        ImGui::TextUnformatted("Path to .slop file");
        if (ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(500);
        const bool enter =
            ImGui::InputText("##path", &typed_path, ImGuiInputTextFlags_EnterReturnsTrue);
        std::error_code ec;
        const bool overwrite =
            save && typed_path != path && std::filesystem::exists(typed_path, ec);
        if (overwrite)
            ImGui::TextUnformatted("An existing file will be replaced.");
        if (!save && document.Dirty)
            ImGui::TextUnformatted("Opening another file will discard unsaved changes.");
        if (!error.empty())
            ImGui::TextWrapped("%s", error.c_str());
        ImGui::BeginDisabled(typed_path.empty());
        if (ImGui::Button(save ? (overwrite ? "Replace" : "Save")
                               : (document.Dirty ? "Discard and open" : "Open")) ||
            (enter && !overwrite && (save || !document.Dirty) && !typed_path.empty())) {
            try {
                if (save)
                    Save(typed_path);
                else
                    Open(typed_path);
                error.clear();
                ImGui::CloseCurrentPopup();
            } catch (const std::exception& e) {
                error = e.what();
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
            error.clear();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    void Draw(ImGuiLayer& ui, bool close_requested) {
        bool open = false, save = false, save_as = false, reset = false;
        if (ImGui::BeginMainMenuBar()) {
            ImGui::TextUnformatted("SLOP");
            ImGui::Separator();
            if (ImGui::BeginMenu("File")) {
                open = ImGui::MenuItem("Open...");
                save = ImGui::MenuItem("Save");
                save_as = ImGui::MenuItem("Save as...");
                ImGui::Separator();
                close_requested |= ImGui::MenuItem("Quit");
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Window")) {
                ImGui::MenuItem("Performance", "F3", &ui.ShowPerformance);
                reset = ImGui::MenuItem("Reset layout");
                ImGui::EndMenu();
            }
            ImGui::Separator();
            ImGui::TextDisabled("%s%s", path.empty() ? "Untitled.slop" : path.c_str(),
                                document.Dirty ? " *" : "");
            ImGui::EndMainMenuBar();
        }

        ui.DockSpace(reset);
        if (ImGui::GetFrameCount() == 1 && !error.empty())
            ImGui::OpenPopup("Open particle");
        if (!ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
            open |= ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_O);
            save |= ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S);
            save_as |= ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S);
        }
        if (save && !path.empty()) {
            try {
                Save(path);
            } catch (const std::exception& e) {
                error = e.what();
                save_as = true;
            }
        }
        if (open || save_as || (save && path.empty())) {
            typed_path = path.empty() ? "firework.slop" : path;
            ImGui::OpenPopup(open ? "Open particle" : "Save particle as");
        }
        if (close_requested) {
            if (document.Dirty)
                ImGui::OpenPopup("Unsaved changes");
            else
                quit = true;
        }
        FileDialog(false);
        FileDialog(true);
        if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Discard changes and quit?");
            if (ImGui::Button("Cancel"))
                ImGui::CloseCurrentPopup();
            ImGui::SameLine();
            if (ImGui::Button("Discard and quit"))
                quit = true;
            ImGui::EndPopup();
        }
    }
};
} // namespace

int main(int argc, char** argv) {
    try {
        SDLWindow window({.Title = "Slop Editor", .Width = 1280, .Height = 800, .Resizable = true});
        SDL_SetWindowMinimumSize(window.GetNativeWindow(), 760, 540);
        SDLDevice device;
        SDLSwapchain swapchain(device, window);
        AssetManager assets(device);
        RenderContext context{device, swapchain, assets};
        ImGuiLayer ui(swapchain);
        ParticleEditor document(context);
        Workspace workspace{document, {}, {}, {}};
        if (argc > 1) {
            try {
                workspace.Open(argv[1]);
            } catch (const std::exception& error) {
                workspace.error = error.what();
                workspace.typed_path = argv[1];
            }
        }
        assets.UploadPending();

        RenderStats stats{};
        while (!workspace.quit) {
            bool close_requested = false;
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                close_requested |=
                    event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED;
            }
            SDLCommandBuffer commands(device);
            const auto size = commands.AcquireSwapchainTexture(swapchain);
            ui.BeginFrame();
            workspace.Draw(ui, close_requested);
            if (size.Width && size.Height) {
                document.Draw(context, commands);
                ui.PerformancePanel(stats);
                ui.Render(commands);
            } else {
                ImGui::EndFrame();
                SDL_Delay(16);
            }
            commands.Submit();
            stats = commands.GetRenderStats();
        }
        return 0;
    } catch (const log::FatalError&) {
        return 1;
    } catch (const std::exception& e) {
        log::Error("{}", e.what());
        return 1;
    }
}
