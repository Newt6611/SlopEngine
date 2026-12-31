#include "engine/app/app.h"
#include "engine/app/runtime_3d.h"
#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"
#include "game_module.h"

#include <SDL3/SDL_main.h>

#include <exception>
#include <stdexcept>

int main(int, char**) {
    try {
        slop::SDLWindow window(
            {.Title = "Jolt | LMB throw, WASD move, Q/E down/up, RMB look, R reset",
             .Width = 1280,
             .Height = 720,
             .Resizable = true});
        slop::SDLInput input(window);
        auto device = slop::CreateDevice();
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        const auto playground = assets.LoadScene("playground.slop");
        slop::Renderer renderer(*device, *swapchain, assets);
        slop::App app(window, input, assets, renderer);
        auto& world = app.GetWorld();
        const auto instance = slop::StartScene3D(world, playground, assets, CreateGameModule());
        if (!instance.Find("lift"))
            throw std::runtime_error("Playground requires a lift");
        const auto& scene = world.get<slop::RenderModule>().Rendering.GetScene();
        return app.Run({.Scene = scene, .MaxDeltaTime = .1f});
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
