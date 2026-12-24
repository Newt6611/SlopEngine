#include "engine/assets/asset_manager.h"
#include "engine/assets/sprite_animation_clip.h"
#include "engine/assets/sprite_animation_library.h"
#include "engine/assets/sprite_sheet.h"
#include "engine/camera/camera.h"
#include "engine/components/button.h"
#include "engine/components/control.h"
#include "engine/components/draggable.h"
#include "engine/components/sprite_animator.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/stack_layout.h"
#include "engine/components/transform.h"
#include "engine/components/ui_image.h"
#include "engine/core/logger.h"
#include "engine/core/timer.h"
#include "engine/ecs/world.h"
#include "engine/input/sdl_input.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/systems/render_system.h"
#include "engine/systems/sprite_animation_system.h"
#include "engine/systems/transform_system.h"
#include "engine/systems/ui_input_system.h"
#include "engine/systems/ui_layout_system.h"
#include "engine/systems/ui_render_system.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>
#include <glm/common.hpp>

#include <chrono>
#include <exception>
#include <memory>
#include <thread>

namespace {

slop::Entity AddSprite(slop::World& world, const slop::Sprite& sprite, glm::vec2 position,
                       float scale, glm::vec2 pivot = {0.5f, 0.5f}) {
    auto entity = world.AddEntity();
    auto& transform = entity.AddComponent<slop::Transform>();
    transform.Position = {position, 0.0f};
    transform.Scale = {scale, scale, 1.0f};
    auto& renderer = entity.AddComponent<slop::SpriteRenderer>();
    renderer.Sprite = &sprite;
    renderer.Pivot = pivot;
    return entity;
}

} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window({
            .Title = "Slop Engine | Shared chest animation | 0.5x   1x   2x",
            .Width = 1280,
            .Height = 720,
            .Resizable = true,
        });
        slop::SDLInput input(window);
        auto device = slop::CreateDevice(slop::Backend::SDL);
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        const auto& atlas = assets.LoadSprite("textures/tiny_dungeon.png");
        const slop::SpriteSheet sheet(*atlas.Texture, 12, 11);
        const slop::Sprite tracks(*atlas.Texture, {144, 80, 48, 48});
        const slop::SpriteAnimationClip open_chest({
            {sheet.GetSprite(5, 7), 0.6},
            {sheet.GetSprite(6, 7), 0.2},
            {sheet.GetSprite(7, 7), 0.2},
            {sheet.GetSprite(8, 7), 0.4},
        });
        const slop::SpriteAnimationClip close_chest({
            {sheet.GetSprite(7, 7), 0.2},
            {sheet.GetSprite(6, 7), 0.2},
            {sheet.GetSprite(5, 7), 0.2},
        });
        slop::SpriteAnimationLibrary animations;
        animations.AddClip("open", open_chest);
        animations.AddClip("close", close_chest);
        assets.UploadPending();

        slop::Renderer renderer(*device, *swapchain, assets,
                                std::make_unique<slop::RenderPipeline2D>());

        slop::Canvas2D canvas({1280, 720});
        slop::World world;
        world.AddSystem<slop::SpriteAnimationSystem>();
        world.AddSystem<slop::TransformSystem>();
        world.AddSystem<slop::UILayoutSystem>(canvas);
        world.AddSystem<slop::UIInputSystem>(canvas, input);
        world.AddSystem<slop::UIRenderSystem>(canvas);
        auto& rendering = world.AddSystem<slop::RenderSystem>();
        // Show the source sheet beside enlarged selections from the same texture.
        AddSprite(world, atlas, {-4.25f, 0}, 0.75f);
        AddSprite(world, tracks, {5.0f, -1.5f}, 1.5f);

        // Each chest borrows the same library and advances its own clock.
        const auto add_chest = [&](float x, float speed) {
            auto chest = AddSprite(world, sheet.GetSprite(5, 7), {x, 1.5f}, 2.0f, {0.5f, 0.0f});
            chest.GetComponent<slop::SpriteRenderer>().Sorting = 1;
            auto& animator = chest.AddComponent<slop::SpriteAnimator>(animations);
            animator.SetSpeed(speed);
            animator.OnFrame("open", 1, [speed] {
                slop::log::Info("Chest at {}x entered the second opening frame", speed);
            });
            // Capture the entity handle so callbacks can look up the current component.
            animator.OnComplete("open", [chest]() mutable {
                chest.GetComponent<slop::SpriteAnimator>().Play("close");
            });
            animator.OnComplete("close", [chest]() mutable {
                chest.GetComponent<slop::SpriteAnimator>().Play("open");
            });
            animator.Play("open");
            return chest;
        };
        add_chest(2.5f, 0.5f);
        auto middle_chest = add_chest(5.0f, 1.0f);
        add_chest(7.5f, 2.0f);

        slop::Camera camera;
        camera.SetPosition({0.0f, 0.0f, 10.0f});
        camera.SetOrthographic(11.25f, 0.1f, 100.0f);

        // Anchor the strip at bottom center, 24 canvas units above the edge.
        auto strip = world.AddEntity();
        strip.AddComponent<slop::Control>(slop::Control{
            .AnchorMin = {0.5f, 1.0f},
            .AnchorMax = {0.5f, 1.0f},
            .OffsetMin = {-128, -88},
            .OffsetMax = {128, -24},
        });
        strip.AddComponent<slop::StackLayout>().Direction = slop::LayoutDirection::HORIZONTAL;
        strip.AddComponent<slop::Button>().OnClick([middle_chest]() mutable {
            auto& animator = middle_chest.GetComponent<slop::SpriteAnimator>();
            if (animator.IsPlaying()) {
                animator.Pause();
            } else {
                animator.Resume();
            }
        });

        glm::vec2 start_offset{};
        auto& drag = strip.AddComponent<slop::Draggable>();
        drag.OnDragStart([&](const slop::DragEvent&) {
            start_offset = strip.GetComponent<slop::Control>().OffsetMin;
        });
        const auto move_strip = [&](const slop::DragEvent& event) {
            auto& rect = strip.GetComponent<slop::Control>();
            const auto size = canvas.GetLogicalSize();
            const auto anchor = size * rect.AnchorMin;
            rect.OffsetMin = glm::clamp(start_offset + (event.Position - event.Start), -anchor,
                                        size - anchor - rect.Size);
            rect.OffsetMax = rect.OffsetMin + rect.Size;
        };
        drag.OnDrag(move_strip);
        drag.OnDragEnd(move_strip);
        drag.OnDragCancel([&](const slop::DragEvent&) {
            auto& rect = strip.GetComponent<slop::Control>();
            rect.OffsetMin = start_offset;
            rect.OffsetMax = start_offset + rect.Size;
        });

        for (int i = 0; i < 4; ++i) {
            auto cell = strip.AddChild();
            cell.AddComponent<slop::Control>();
            cell.AddComponent<slop::UIImage>(&sheet.GetSprite(5 + i, 7));
        }

        slop::Timer timer;
        while (true) {
            window.PollEvents();
            if (window.ShouldClose()) {
                break;
            }
            input.Update();
            timer.Tick();
            canvas.Begin(window.GetDrawableSize());
            world.Update(timer.GetDeltaTime());

            const auto& button = strip.GetComponent<slop::Button>();
            if (button.Hovered) {
                const auto& rect = strip.GetComponent<slop::Control>();
                canvas.FillRect(rect.Position, rect.Size, {1, 1, 1, button.Down ? 0.25f : 0.1f});
            }

            // Draw the selection outline over the images submitted by UIRenderSystem.
            const auto* current = middle_chest.GetComponent<slop::SpriteRenderer>().Sprite;
            for (auto child : strip.GetChildren()) {
                if (child.GetComponent<slop::UIImage>().Sprite == current) {
                    const auto& cell = child.GetComponent<slop::Control>();
                    canvas.DrawRect(cell.Position, cell.Size, {1.0f, 0.65f, 0.2f, 1.0f}, 2.0f);
                }
            }
            renderer.Render(rendering.GetScene(), camera, canvas);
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
