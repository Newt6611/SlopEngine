#include "engine/app/app.h"
#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/components/fly_camera_controller.h"
#include "engine/components/light.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"
#include "examples/graphics_backend.h"

#include <SDL3/SDL_main.h>

#include <exception>

int main(int argc, char** argv) {
    try {
        slop::SDLWindow window({
            .Title = "Slop Engine",
            .Width = 1280,
            .Height = 720,
            .Resizable = true,
        });
        slop::SDLInput input(window);
        auto device = slop::CreateDevice(slop::examples::SelectGraphicsBackend(argc, argv));
        slop::log::Info("GPU backend: {}", device->GetDriverName());
        auto swapchain = device->CreateSwapchain(window);

        slop::AssetManager assets(*device);
        const auto& model = assets.LoadModel("models/shader_ball.glb");
        const auto& ground = assets.LoadModel("models/ground.glb");

        slop::Renderer renderer(*device, *swapchain, assets);
        slop::App app(window, input, assets, renderer);
        auto& world = app.GetWorld();
        world.import<slop::CameraModule>();
        auto& rendering =
            world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering;

        auto ball = world.entity();
        ball.add<slop::Transform>();
        ball.emplace<slop::MeshRenderer>(model);

        auto floor = world.entity();
        auto& floor_transform = floor.ensure<slop::Transform>();
        floor_transform.Position = {0.0f, -1.2f, 0.0f};
        floor_transform.Scale = {5.0f, 1.0f, 3.5f};
        floor.emplace<slop::MeshRenderer>(ground);

        world.entity().emplace<slop::DirectionalLight>(slop::DirectionalLight{
            .SurfaceToLight = {-0.4f, 0.8f, 0.5f},
            .Color = {1.0f, 0.95f, 0.8f},
            .Intensity = 1.0f,
        });
        auto blue = world.entity();
        blue.ensure<slop::Transform>().Position = {1.25f, -0.55f, 1.65f};
        blue.emplace<slop::PointLight>(
            slop::PointLight{.Color = {0.15f, 0.45f, 1.0f}, .Intensity = 1.5f});
        auto orange = world.entity();
        orange.ensure<slop::Transform>().Position = {-1.6f, 0.65f, 0.8f};
        orange.emplace<slop::PointLight>(
            slop::PointLight{.Color = {1.0f, 0.25f, 0.08f}, .Intensity = 1.2f});

        auto camera = world.entity();
        camera.emplace<slop::Transform>(slop::Transform{
            .Position = {0.0f, 0.8f, 3.15f},
            .Rotation = glm::angleAxis(glm::radians(-16.0f), glm::vec3{1, 0, 0}),
        });
        camera.add<slop::Camera>();
        camera.add<slop::ActiveCamera>();
        camera.ensure<slop::FlyCameraController>().EnableLightPreview = true;

        auto flashlight = slop::AddChild(camera);
        flashlight.add<slop::Transform>();
        flashlight.ensure<slop::SpotLight>().Intensity = 2.0f;

        return app.Run({.Scene = rendering.GetScene(), .MaxDeltaTime = 0.1f});
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
