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

void AddSprite(slop::World& world, const slop::Sprite& sprite, glm::vec2 position, glm::vec2 size) {
    auto entity = world.AddEntity();
    entity.AddComponent<slop::Transform>().Position = {position, 0.0f};
    auto& renderer = entity.AddComponent<slop::SpriteRenderer>();
    renderer.Sprite = &sprite;
    renderer.Size = size;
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
        AddSprite(world, atlas, {-272, 0}, {576, 528});
        AddSprite(world, sheet.GetSprite(0, 7), {160, 160}, {128, 128});
        AddSprite(world, sheet.GetSprite(0, 9), {320, 160}, {128, 128});
        AddSprite(world, sheet.GetSprite(5, 7), {480, 160}, {128, 128});
        AddSprite(world, tracks, {320, -96}, {288, 288});

        slop::Camera camera;
        camera.SetPosition({0.0f, 0.0f, 10.0f});
        camera.SetOrthographic(720.0f, 0.1f, 100.0f);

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
