#include "engine/assets/asset_manager.h"
#include "engine/assets/sprite_sheet.h"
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
#include <exception>
#include <memory>
#include <thread>

namespace {

void AddSprite(slop::World& world, const slop::Sprite& sprite, glm::vec2 position, float scale,
               glm::vec2 pivot = {0.5f, 0.5f}) {
    auto entity = world.AddEntity();
    auto& transform = entity.AddComponent<slop::Transform>();
    transform.Position = {position, 0.0f};
    transform.Scale = {scale, scale, 1.0f};
    auto& renderer = entity.AddComponent<slop::SpriteRenderer>();
    renderer.Sprite = &sprite;
    renderer.Pivot = pivot;
}

} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window({
            .Title = "Slop Engine | Tiny Dungeon Sprite Sheet",
            .Width = 1280,
            .Height = 720,
            .Resizable = true,
        });
        auto device = slop::CreateDevice(slop::Backend::SDL);
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        const auto& atlas = assets.LoadSprite("textures/tiny_dungeon.png");
        const slop::SpriteSheet sheet(*atlas.Texture, 12, 11);
        const slop::Sprite tracks(*atlas.Texture, {144, 80, 48, 48});
        assets.UploadPending();

        slop::Renderer renderer(*device, *swapchain, assets,
                                std::make_unique<slop::RenderPipeline2D>());

        slop::World world;
        auto& rendering = world.AddSystem<slop::RenderSystem>();
        // Show the source sheet beside enlarged selections from the same texture.
        AddSprite(world, atlas, {-4.25f, 0}, 0.75f);
        // Align the three tiles along their bottom edges.
        const glm::vec2 bottom_center{0.5f, 0.0f};
        AddSprite(world, sheet.GetSprite(0, 7), {2.5f, 1.5f}, 2.0f, bottom_center);
        AddSprite(world, sheet.GetSprite(0, 9), {5.0f, 1.5f}, 2.0f, bottom_center);
        AddSprite(world, sheet.GetSprite(5, 7), {7.5f, 1.5f}, 2.0f, bottom_center);
        AddSprite(world, tracks, {5.0f, -1.5f}, 1.5f);

        slop::Camera camera;
        camera.SetPosition({0.0f, 0.0f, 10.0f});
        camera.SetOrthographic(11.25f, 0.1f, 100.0f);

        slop::Timer timer;
        while (true) {
            window.PollEvents();
            if (window.ShouldClose()) {
                break;
            }
            timer.Tick();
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
