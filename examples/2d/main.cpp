#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/core/timer.h"
#include "engine/ecs/world.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/systems/render_system.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <chrono>
#include <cmath>
#include <exception>
#include <memory>
#include <thread>

namespace {

void CreateSprites(slop::World& world, const slop::Sprite& checker, const slop::Sprite& half,
                   const slop::Sprite& quarter) {
    const glm::vec4 mint{0.05f, 0.92f, 0.72f, 1.0f};
    const glm::vec4 violet{0.40f, 0.18f, 1.0f, 1.0f};
    const glm::vec4 coral{1.0f, 0.22f, 0.12f, 1.0f};

    for (int y = -2; y <= 2; ++y) {
        for (int x = -5; x <= 5; ++x) {
            auto tile = world.AddEntity();
            tile.AddComponent<slop::Transform>().Position = {x, y, 0.0f};
            auto& renderer = tile.AddComponent<slop::SpriteRenderer>();
            renderer.Size = {0.96f, 0.96f};
            // Alternate solid tiles with three regions of the same texture.
            if ((x + y) % 2 == 0) {
                const int column = std::abs(x);
                renderer.Sprite = &checker;
                if (column >= 4) {
                    renderer.Sprite = &quarter;
                } else if (column >= 2) {
                    renderer.Sprite = &half;
                }
            }

            const float t = (x + 0.5f * y) / 6.0f;
            renderer.Color = t < 0 ? glm::mix(violet, mint, -t) : glm::mix(violet, coral, t);
            renderer.Color.a = 0.65f;
        }
    }
}

} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window({
            .Title = "Slop Engine | 2D Sprite Batch",
            .Width = 1280,
            .Height = 720,
            .Resizable = true,
        });
        auto device = slop::CreateDevice(slop::Backend::SDL);
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        const auto& checker = assets.LoadSprite("textures/checker.png");
        const slop::Sprite half{.Texture = checker.Texture, .UVMax = {0.5f, 0.5f}};
        const slop::Sprite quarter{.Texture = checker.Texture, .UVMax = {0.25f, 0.25f}};
        assets.UploadPending();

        slop::Renderer renderer(*device, *swapchain, assets,
                                std::make_unique<slop::RenderPipeline2D>());

        slop::World world;
        auto& rendering = world.AddSystem<slop::RenderSystem>();
        CreateSprites(world, checker, half, quarter);

        slop::Camera camera;
        camera.SetPosition({0.0f, 0.0f, 10.0f});
        camera.SetOrthographic(7.5f, 0.1f, 100.0f);

        slop::Timer timer;
        float time = 0.0f;
        while (true) {
            window.PollEvents();
            if (window.ShouldClose()) {
                break;
            }
            timer.Tick();
            time += timer.GetDeltaTime();
            world.Each<slop::Transform, const slop::SpriteRenderer>(
                [&](slop::Transform& transform, const slop::SpriteRenderer&) {
                    const auto& p = transform.Position;
                    const float angle = 0.78f * std::sin(2.0f * time - 0.45f * p.x + 0.3f * p.y);
                    transform.Rotation = glm::angleAxis(angle, glm::vec3{0, 0, 1});
                });

            world.Update(timer.GetDeltaTime());
            renderer.Render(rendering.GetScene(), camera);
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
