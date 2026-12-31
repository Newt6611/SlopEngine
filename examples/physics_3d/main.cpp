#include "engine/app/app.h"
#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/components/box_collider_3d.h"
#include "engine/components/fly_camera_controller.h"
#include "engine/components/light.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/sphere_collider_3d.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <algorithm>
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
        const auto& deck = assets.LoadModel("models/deck.glb");
        const auto& lift = assets.LoadModel("models/lift.glb");
        const auto& crate = assets.LoadModel("models/crate.glb");
        slop::Renderer renderer(*device, *swapchain, assets);
        slop::App app(window, input, assets, renderer);
        auto& world = app.GetWorld();
        world.import<slop::Physics3DModule>();
        world.import<slop::CameraModule>();
        const auto& scene =
            world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering.GetScene();

        const glm::vec3 eye{4.2f, 5.8f, 10.f};
        const glm::vec3 target{-1.6f, 1.8f, 0};
        auto camera =
            world.entity()
                .set<slop::Transform>(
                    {.Position = eye,
                     .Rotation = glm::quatLookAtRH(glm::normalize(target - eye), {0, 1, 0})})
                .add<slop::ActiveCamera>()
                .add<slop::FlyCameraController>();
        camera.add<slop::Camera>();
        world.entity().set<slop::DirectionalLight>(
            {.SurfaceToLight = {-.55f, 1.f, .45f}, .Color = {1.f, .95f, .86f}, .Intensity = 1.3f});

        // Each model is a centered unit box. Transform scale sizes both mesh and collider.
        auto box = [&](const slop::Model& model, slop::BodyType type, glm::vec3 position,
                       glm::vec3 size) {
            return world.entity()
                .set<slop::Transform>({.Position = position, .Scale = size})
                .set<slop::RigidBody3D>({.Type = type})
                .add<slop::BoxCollider3D>()
                .emplace<slop::MeshRenderer>(model);
        };
        box(deck, slop::BodyType::STATIC, {0, -.18f, 0}, {9, .36f, 6});

        flecs::entity platform;
        std::vector<flecs::entity> crates;
        std::vector<flecs::entity> balls;
        float elapsed = 0;
        auto reset = [&] {
            for (auto ball : balls)
                ball.destruct();
            balls.clear();
            for (auto entity : crates)
                entity.destruct();
            crates.clear();
            if (platform)
                platform.destruct();
            elapsed = 0;
            platform = box(lift, slop::BodyType::KINEMATIC, {2.25f, .2f, 0}, {2.6f, .32f, 2.2f});
            constexpr glm::vec3 size{.86f};
            for (int row = 0; row < 4; ++row) {
                const int count = 4 - row;
                for (int i = 0; i < count; ++i) {
                    const float x = -1.6f + (i - .5f * (count - 1)) * .95f;
                    crates.push_back(
                        box(crate, slop::BodyType::DYNAMIC, {x, 1.1f + row * 1.12f, 0}, size));
                }
            }
            for (float x : {1.75f, 2.75f})
                crates.push_back(box(crate, slop::BodyType::DYNAMIC, {x, 1.2f, 0}, size));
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
                    const float fov = std::max(glm::radians(40.f), 2.f * std::atan(.68f / aspect));
                    auto& view = camera.get_mut<slop::Camera>();
                    view.SetPerspective(fov, .1f, 100.f);
                    view.SetAspectRatio(aspect);
                    if (input.GetMouseButtonPressed(slop::MouseButton::LEFT))
                        throw_ball(pixels);
                }
                elapsed += it.delta_time();
                platform.get_mut<slop::Transform>().Position.y =
                    .2f + 1.15f * (1.f - std::cos(elapsed * 1.5f));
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
