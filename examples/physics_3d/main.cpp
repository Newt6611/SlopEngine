#include "engine/app/app.h"
#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/scene_3d.h"
#include "engine/components/sphere_collider_3d.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <cmath>
#include <exception>
#include <vector>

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
        const auto& ball_model = assets.LoadModel("models/ball.glb");
        const auto playground = assets.LoadScene("playground.slop");
        slop::Renderer renderer(*device, *swapchain, assets);
        slop::App app(window, input, assets, renderer);
        auto& world = app.GetWorld();
        world.import<slop::Physics3DModule>();
        world.import<slop::CameraModule>();
        const auto& scene =
            world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering.GetScene();

        slop::SceneInstance instance;
        flecs::entity camera, platform;
        std::vector<flecs::entity> balls;
        float elapsed = 0;
        float platform_height = 0;
        auto reset = [&] {
            for (auto ball : balls)
                ball.destruct();
            balls.clear();
            for (auto entity : instance.Entities)
                if (entity.is_alive())
                    entity.destruct();
            instance = playground.Instantiate(world);
            for (auto entity : instance.Entities) {
                if (auto* model = entity.try_get<slop::Model3D>())
                    entity.emplace<slop::MeshRenderer>(assets.LoadModel(model->Path));
            }
            camera = instance.Find("camera");
            platform = instance.Find("lift");
            if (!camera || !camera.has<slop::Camera3D>() || !platform)
                throw std::runtime_error("Playground requires a Camera3D named camera and a lift");
            camera.add<slop::ActiveCamera>().add<slop::Camera>();
            platform_height = platform.get<slop::Transform>().Position.y;
            elapsed = 0;
        };
        reset();

        auto throw_ball = [&](glm::vec2 pixels) {
            const auto& pose = camera.get<slop::Transform>();
            // The cursor is in drawable pixels. Captured mouse look aims straight ahead.
            glm::vec2 ndc{0};
            if (!input.IsMouseCaptured() && input.HasMouseFocus())
                ndc = (input.GetMousePosition() / pixels * 2.f - 1.f) * glm::vec2{1, -1};
            const auto projection = camera.get<slop::Camera>().GetProjectionMatrix();
            const auto ray = glm::inverse(projection) * glm::vec4(ndc, 1, 1);
            const auto direction = pose.Rotation * glm::normalize(glm::vec3(ray));

            // Bound the number of projectiles even if they all stay on the deck.
            if (balls.size() >= 32) {
                balls.front().destruct();
                balls.erase(balls.begin());
            }
            constexpr float mass = 1.5f;
            constexpr float speed = 32.f;
            auto ball = world.entity()
                            .set<slop::Transform>({.Position = pose.Position + direction * .65f,
                                                   .Scale = glm::vec3{.54f}})
                            .set<slop::RigidBody3D>(
                                {.Type = slop::BodyType::DYNAMIC, .Mass = mass, .Continuous = true})
                            .add<slop::SphereCollider3D>()
                            .emplace<slop::MeshRenderer>(ball_model);
            ball.emit<slop::ApplyImpulse3D>({direction * (mass * speed)});
            balls.push_back(ball);
        };

        world.system<>().kind<slop::phase::Gameplay>().immediate().run([&](flecs::iter& it) {
            slop::GuardCallback(it, [&] {
                if (input.GetKeyPressed(slop::Key::R))
                    reset();
                std::erase_if(balls, [](flecs::entity ball) {
                    if (ball.get<slop::Transform>().Position.y >= -15.f)
                        return false;
                    ball.destruct();
                    return true;
                });
                // Keep the deck in view when the window is tiled vertically.
                const auto pixels = window.GetDrawableSize();
                if (pixels.x > 0 && pixels.y > 0) {
                    const float aspect = static_cast<float>(pixels.x) / pixels.y;
                    camera.set<slop::Camera>(camera.get<slop::Camera3D>().MakeCamera(aspect));
                    if (input.GetMouseButtonPressed(slop::MouseButton::LEFT))
                        throw_ball(pixels);
                }
                elapsed += it.delta_time();
                platform.get_mut<slop::Transform>().Position.y =
                    platform_height + 1.15f * (1.f - std::cos(elapsed * 1.5f));
            });
        });

        return app.Run({.Scene = scene, .MaxDeltaTime = .1f});
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
