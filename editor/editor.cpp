#include "editor.h"
#include "imgui_layer.h"
#include "workspace.h"

#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdl3.h>
#include <imgui.h>

using namespace editor;

int slop::RunEditor(int argc, char** argv, GameModule config) {
    try {
        SDLWindow window({.Title = "Slop Editor", .Width = 1280, .Height = 800, .Resizable = true});
        SDL_SetWindowMinimumSize(window.GetNativeWindow(), 760, 540);
        auto device = CreateDevice();
        auto swapchain = device->CreateSwapchain(window);
        AssetManager assets(*device);
        RenderContext context{*device, *swapchain, assets};
        ImGuiLayer ui(window.GetNativeWindow(), *swapchain);
        Workspace workspace(context, config);
        for (int i = 1; i < argc; ++i)
            workspace.Open(argv[i], i == 1);
        assets.UploadPending();

        RenderStats stats{};
        while (!workspace.Quit) {
            bool close_requested = false;
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                ImGui_ImplSDL3_ProcessEvent(&event);
                if (event.type == SDL_EVENT_DROP_FILE && event.drop.data)
                    workspace.DropImage(event.drop.data);
                close_requested |=
                    event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED;
            }
            device->ProcessEvents();
            auto commands = device->CreateCommandBuffer();
            const auto size = commands->AcquireSwapchainTexture(*swapchain);
            ui.BeginFrame();
            workspace.Draw(ui, *commands, close_requested);
            if (size.Width && size.Height) {
                ui.PerformancePanel(stats);
                ui.Render(*commands);
            } else {
                ImGui::EndFrame();
                SDL_Delay(16);
            }
            commands->Submit();
            workspace.FinishFrame();
            stats = commands->GetRenderStats();
        }
        return 0;
    } catch (const log::FatalError&) {
        return 1;
    } catch (const std::exception& e) {
        log::Error("{}", e.what());
        return 1;
    }
}
