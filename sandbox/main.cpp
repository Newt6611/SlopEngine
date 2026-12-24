#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/components/light.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/core/timer.h"
#include "engine/ecs/world.h"
#include "engine/input/sdl_input.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/systems/render_system.h"
#include "engine/systems/transform_system.h"
#include "engine/window/sdl_window.h"
#include "sandbox/camera_controller.h"

#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <exception>
#include <thread>

int main(int, char**) {
    try {
        slop::SDLWindow window({
            .Title = "Slop Engine",
            .Width = 1280,
            .Height = 720,
            .Resizable = true,
        });
        slop::SDLInput input(window);
        auto device = slop::CreateDevice(slop::Backend::SDL);
        slop::log::Info("GPU backend: {}", device->GetDriverName());
        auto swapchain = device->CreateSwapchain(window);

        slop::AssetManager assets(*device);
        const auto& model = assets.LoadModel("models/shader_ball.glb");
        const auto& ground = assets.LoadModel("models/ground.glb");
        assets.UploadPending();

        slop::Renderer renderer(*device, *swapchain, assets);
        slop::World world;
        world.AddSystem<slop::TransformSystem>();
        auto& rendering = world.AddSystem<slop::RenderSystem>();

        auto ball = world.AddEntity();
        ball.AddComponent<slop::Transform>();
        ball.AddComponent<slop::MeshRenderer>(model);

        auto floor = world.AddEntity();
        auto& floor_transform = floor.AddComponent<slop::Transform>();
        floor_transform.Position = {0.0f, -1.2f, 0.0f};
        floor_transform.Scale = {5.0f, 1.0f, 3.5f};
        floor.AddComponent<slop::MeshRenderer>(ground);

        world.AddEntity().AddComponent<slop::DirectionalLight>(slop::DirectionalLight{
            .SurfaceToLight = {-0.4f, 0.8f, 0.5f},
            .Color = {1.0f, 0.95f, 0.8f},
            .Intensity = 1.0f,
        });
        world.AddEntity().AddComponent<slop::PointLight>(slop::PointLight{
            .Position = {1.25f, -0.55f, 1.65f}, .Color = {0.15f, 0.45f, 1.0f}, .Intensity = 1.5f});
        world.AddEntity().AddComponent<slop::PointLight>(slop::PointLight{
            .Position = {-1.6f, 0.65f, 0.8f}, .Color = {1.0f, 0.25f, 0.08f}, .Intensity = 1.2f});
        auto flashlight = world.AddEntity();
        flashlight.AddComponent<slop::SpotLight>().Intensity = 2.0f;

        slop::Camera camera;
        slop::CameraController controller(camera, input);
        slop::Timer timer;
        while (true) {
            window.PollEvents();
            if (window.ShouldClose()) {
                break;
            }

            timer.Tick();
            input.Update();
            const float delta_time = std::min(timer.GetDeltaTime(), 0.1f);
            const bool preview_light = input.GetKeyDown(slop::Key::L);
            if (preview_light) {
                if (input.IsMouseCaptured()) {
                    input.SetMouseCapture(false);
                }
            } else {
                // Limit movement after a pause or a blocking window resize.
                controller.Update(delta_time);
            }

            auto& spot = flashlight.GetComponent<slop::SpotLight>();
            spot.Position = camera.GetPosition();
            spot.Forward = camera.GetForward();
            world.Update(delta_time);

            renderer.Render(rendering.GetScene(), camera, preview_light);

            // Limit polling even when a minimized window has no texture.
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }

    return 0;
}
