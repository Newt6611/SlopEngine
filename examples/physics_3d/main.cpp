#include "engine/app/app.h"
#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/scene_3d.h"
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
        slop::App app(window, input, assets, renderer, CreateGameModule());
        auto& world = app.GetWorld();
        world.import<slop::Physics3DModule>();
        world.import<slop::CameraModule>();

        auto instance = playground.Instantiate(world);
        auto camera = instance.Find("camera");
        if (!camera || !camera.has<slop::Camera3D>() || !instance.Find("lift"))
            throw std::runtime_error("Playground requires a Camera3D named camera and a lift");
        camera.add<slop::ActiveCamera>().add<slop::Camera>();
        world.emplace<slop::Viewport3D>();
        world.system<>().kind<slop::phase::BeginFrame>().immediate().run([&](flecs::iter&) {
            const glm::vec2 pixels = window.GetDrawableSize();
            auto& viewport = world.get_mut<slop::Viewport3D>();
            viewport.Size = pixels;
            if (pixels.x > 0 && pixels.y > 0) {
                auto view = camera.get<slop::Camera3D>().MakeCamera(pixels.x / pixels.y);
                camera.set<slop::Camera>(view);
                viewport.Projection = view.GetProjectionMatrix();
            }
        });

        // Resolve both scene models and models spawned by gameplay before render extraction.
        world.system<const slop::Model3D>()
            .without<slop::MeshRenderer>()
            .kind<slop::phase::RenderExtract>()
            .each([&](flecs::iter& it, std::size_t i, const slop::Model3D& model) {
                slop::GuardCallback(it, [&] {
                    it.entity(i).emplace<slop::MeshRenderer>(assets.LoadModel(model.Path));
                });
            });
        const auto& scene =
            world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering.GetScene();

        return app.Run({.Scene = scene, .MaxDeltaTime = .1f});
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
