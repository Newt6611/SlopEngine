#include "engine/app/app.h"
#include "engine/assets/animation_clip.h"
#include "engine/assets/animation_library.h"
#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/components/animation_player.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/hierarchy.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <exception>
#include <memory>

int main(int, char**) {
    try {
        slop::SDLWindow window({.Title = "Slop Engine | Animation - Click to pause or resume",
                                .Width = 960,
                                .Height = 540,
                                .Resizable = true});
        slop::SDLInput input(window);
        auto device = slop::CreateDevice(slop::Backend::SDL);
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        slop::Renderer renderer(*device, *swapchain, assets,
                                std::make_unique<slop::RenderPipeline2D>());

        const glm::quat upright{1, 0, 0, 0};
        const glm::vec3 axis{0, 0, 1};
        const glm::vec4 mint{0.08f, 0.95f, 0.72f, 1};
        const glm::vec4 coral{1, 0.24f, 0.12f, 1};
        const slop::AnimationClip jump({
            slop::AnimationTrack<float>("Body/Transform.Position.y", {{0, 0.6f},
                                                                      {0.2, 0.4f},
                                                                      {0.4, 2.4f},
                                                                      {0.6, 3.5f},
                                                                      {0.8, 3.8f},
                                                                      {1.0, 3.5f},
                                                                      {1.2, 2.4f},
                                                                      {1.4, 0.4f},
                                                                      {1.6, 0.6f},
                                                                      {2, 0.6f}}),
            slop::AnimationTrack<glm::vec3>("Body/Transform.Scale", {{0, {1, 1, 1}},
                                                                     {0.2, {1.3f, 0.66f, 1}},
                                                                     {0.4, {0.85f, 1.2f, 1}},
                                                                     {0.8, {1, 1, 1}},
                                                                     {1.2, {0.85f, 1.2f, 1}},
                                                                     {1.4, {1.3f, 0.66f, 1}},
                                                                     {1.6, {1, 1, 1}}}),
            slop::AnimationTrack<glm::quat>("Body/Transform.Rotation",
                                            {{0.2, upright},
                                             {0.5, glm::angleAxis(-0.45f, axis)},
                                             {1.1, glm::angleAxis(0.45f, axis)},
                                             {1.4, upright}}),
            slop::AnimationTrack<glm::vec4>("Body/SpriteRenderer.Color",
                                            {{0.2, mint}, {0.8, coral}, {1.4, mint}}),
            slop::AnimationTrack<float>("Shadow/Transform.Scale.x",
                                        {{0.2, 1.6f}, {0.8, 0.5f}, {1.4, 1.6f}}),
            slop::AnimationTrack<float>("Shadow/SpriteRenderer.Color.w",
                                        {{0.2, 0.85f}, {0.8, 0.0f}, {1.4, 0.85f}}),
        });
        slop::AnimationLibrary library;
        library.AddClip("Jump", jump);

        slop::App app(window, input, assets, renderer);
        auto& world = app.GetWorld();
        const auto& scene =
            world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering.GetScene();
        world.import<slop::AnimationModule>();

        auto camera = world.entity();
        camera.ensure<slop::Transform>().Position.z = 10;
        camera.ensure<slop::Camera>().SetOrthographic(6.5f, 0.1f, 100);
        camera.add<slop::ActiveCamera>();

        // Each root keeps its own horizontal position while the clip moves its children.
        for (int i = 0; i < 3; ++i) {
            auto root = world.entity();
            root.ensure<slop::Transform>().Position = {3.4f * (i - 1), -2.1f, 0};

            auto body = slop::AddChild(root).set_name("Body").add<slop::Transform>();
            body.ensure<slop::SpriteRenderer>().Size = glm::vec2{1.2f};
            for (float x : {-0.23f, 0.23f}) {
                auto eye = slop::AddChild(body);
                eye.ensure<slop::Transform>().Position = {x, 0.08f, 0};
                auto& sprite = eye.ensure<slop::SpriteRenderer>();
                sprite.Size = glm::vec2{0.13f, 0.27f};
                sprite.Color = {0.01f, 0.01f, 0.04f, 1};
                sprite.Sorting = 1;
            }

            auto shadow = slop::AddChild(root).set_name("Shadow").add<slop::Transform>();
            auto& strip = shadow.ensure<slop::SpriteRenderer>();
            strip.Size = glm::vec2{1, 0.08f};
            strip.Color = mint;
            strip.Sorting = -1;

            auto& player =
                root.emplace<slop::AnimationPlayer>(library).get_mut<slop::AnimationPlayer>();
            player.Play("Jump", true);
            player.SetSpeed(0.5f * (i + 1));
        }

        return app.Run({
            .Scene = scene,
            .MaxDeltaTime = 0.1f,
            .BeforeUpdate =
                [&](float) {
                    if (input.GetMouseButtonPressed(slop::MouseButton::LEFT)) {
                        world.each([](slop::AnimationPlayer& player) {
                            if (player.IsPlaying())
                                player.Pause();
                            else
                                player.Resume();
                        });
                    }
                },
        });
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
