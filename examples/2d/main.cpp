#include "engine/app/app.h"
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
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/post_process_2d.h"
#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>
#include <glm/common.hpp>
#include <glm/gtc/color_space.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <string_view>

namespace {

class OffscreenPipeline final : public slop::RenderPipeline {
public:
    explicit OffscreenPipeline(const slop::Input& input) : input_(input) {}

    void Init(slop::RenderContext& context) override {
        using Output = slop::PostProcess2D::Output;
        post_.Init(context);
        grayscale_ = post_.CreateEffect(context, "grayscale", Output::WINDOW);
        bright_ = post_.CreateEffect(context, "bright_pass", Output::TEXTURE);
        blur_ = post_.CreateEffect(context, "blur", Output::TEXTURE);
        composite_ = post_.CreateEffect(context, "bloom", Output::WINDOW, 2);
        bright_preview_ = post_.CreateEffect(context, "bright_pass", Output::WINDOW);
        blur_preview_ = post_.CreateEffect(context, "blur", Output::WINDOW);
    }

    void Render(slop::RenderContext& context, slop::RenderFrame& frame,
                const slop::RenderScene& scene, const slop::Camera& camera) override {
        const int step = input_.GetKeyPressed(slop::Key::W) - input_.GetKeyPressed(slop::Key::S);
        const int stops =
            input_.GetKeyPressed(slop::Key::ENTER) ? 0 : std::clamp(exposure_stops_ + step, -4, 4);
        if (stops != exposure_stops_) {
            exposure_stops_ = stops;
            slop::log::Info("Exposure {:+} EV", exposure_stops_);
        }

        const auto [width, height] = frame.Size;
        const auto clear = glm::convertSRGBToLinear(glm::vec3{0.06f, 0.08f, 0.16f});
        const auto original =
            post_.RenderScene(context, frame, scene, camera, {clear.r, clear.g, clear.b, 1});
        const std::uint32_t encode_srgb = !context.Swapchain.EncodesSRGB();
        if (input_.GetKeyDown(slop::Key::Q)) {
            post_.Draw(frame.Commands, *grayscale_, {original}, nullptr, encode_srgb);
            return;
        }

        // Only light brighter than SDR white contributes to bloom.
        constexpr float threshold = 1.0f;
        if (input_.GetKeyDown(slop::Key::R)) {
            post_.Draw(frame.Commands, *bright_preview_, {original}, nullptr,
                       BrightUniform{threshold, encode_srgb});
            return;
        }

        const bool preview_blur = input_.GetKeyDown(slop::Key::E);
        const auto highlights = post_.PrepareTarget(context.Device, frame.Size, highlights_);
        if (!preview_blur) {
            post_.Draw(frame.Commands, *bright_, {original}, highlights_.get(),
                       BrightUniform{threshold, 0});
        }

        const auto horizontal = post_.PrepareTarget(context.Device, frame.Size, intermediate_);
        post_.Draw(frame.Commands, *blur_, {preview_blur ? original : highlights},
                   intermediate_.get(), BlurUniform{1.0f / width, 0.0f, 0});
        if (preview_blur) {
            post_.Draw(frame.Commands, *blur_preview_, {horizontal}, nullptr,
                       BlurUniform{0.0f, 1.0f / height, encode_srgb});
            return;
        }

        // Horizontal blur has consumed the sharp highlights, so reuse their texture.
        post_.Draw(frame.Commands, *blur_, {horizontal}, highlights_.get(),
                   BlurUniform{0.0f, 1.0f / height, 0});
        post_.Draw(frame.Commands, *composite_, {original, highlights}, nullptr,
                   BloomUniform{0.8f, encode_srgb, !input_.GetKeyDown(slop::Key::L),
                                std::exp2(static_cast<float>(exposure_stops_))});
    }

private:
    struct BloomUniform {
        float Strength;
        std::uint32_t EncodeSRGB;
        std::uint32_t ToneMap;
        float Exposure;
    };

    struct BrightUniform {
        float Threshold;
        std::uint32_t EncodeSRGB;
    };

    struct BlurUniform {
        float StepX;
        float StepY;
        std::uint32_t EncodeSRGB;
        std::uint32_t Padding = 0;
    };

    const slop::Input& input_;
    int exposure_stops_ = 0;
    slop::PostProcess2D post_{slop::TextureFormat::RGBA16_FLOAT};
    std::unique_ptr<slop::Texture> highlights_;
    std::unique_ptr<slop::Texture> intermediate_;
    std::unique_ptr<slop::GraphicsPipeline> bright_;
    std::unique_ptr<slop::GraphicsPipeline> grayscale_;
    std::unique_ptr<slop::GraphicsPipeline> blur_;
    std::unique_ptr<slop::GraphicsPipeline> composite_;
    std::unique_ptr<slop::GraphicsPipeline> bright_preview_;
    std::unique_ptr<slop::GraphicsPipeline> blur_preview_;
};

flecs::entity AddSprite(flecs::world& world, const slop::Sprite& sprite, glm::vec2 position,
                        float scale, glm::vec2 pivot = {0.5f, 0.5f}) {
    auto entity = world.entity();
    auto& transform = entity.ensure<slop::Transform>();
    transform.Position = {position, 0.0f};
    transform.Scale = {scale, scale, 1.0f};
    auto& renderer = entity.ensure<slop::SpriteRenderer>();
    renderer.Sprite = &sprite;
    renderer.Pivot = pivot;
    return entity;
}

} // namespace

int main([[maybe_unused]] int argc, [[maybe_unused]] char** argv) {
    try {
        slop::SDLWindow window({
            .Title = "HDR Bloom | W/S exposure, Enter reset | Hold L bypass tone mapping, "
                     "Q grayscale, E blur, R highlights",
            .Width = 1280,
            .Height = 720,
            .Resizable = true,
        });
        slop::SDLInput input(window);
        auto backend = slop::Backend::SDL;
#ifdef __APPLE__
        const std::span args(argv + 1, argc - 1);
        if (std::ranges::find(args, std::string_view("--sdl")) == args.end())
            backend = slop::Backend::Dawn;
#endif
        auto device = slop::CreateDevice(backend);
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

        slop::Renderer renderer(*device, *swapchain, assets,
                                std::make_unique<OffscreenPipeline>(input));

        slop::Canvas2D canvas({1280, 720});
        slop::App app(window, input, assets, renderer);
        auto& world = app.GetWorld();
        auto& rendering =
            world.import<slop::RenderModule>().get_mut<slop::RenderModule>().Rendering;
        world.emplace<slop::UIModule::Resources>(canvas, &input);
        world.import<slop::UIModule>();
        world.import<slop::AnimationModule>();

        // Each chest borrows the same library and advances its own clock.
        const auto add_chest = [&](float x, float speed) {
            auto chest = AddSprite(world, sheet.GetSprite(5, 7), {x, 1.5f}, 2.0f, {0.5f, 0.0f});
            chest.get_mut<slop::SpriteRenderer>().Sorting = 1;
            auto& animator =
                chest.emplace<slop::SpriteAnimator>(animations).get_mut<slop::SpriteAnimator>();
            animator.SetSpeed(speed);
            animator.OnFrame("open", 1, [speed] {
                slop::log::Info("Chest at {}x entered the second opening frame", speed);
            });
            // Capture the entity handle so callbacks can look up the current component.
            animator.OnComplete(
                "open", [chest]() mutable { chest.get_mut<slop::SpriteAnimator>().Play("close"); });
            animator.OnComplete(
                "close", [chest]() mutable { chest.get_mut<slop::SpriteAnimator>().Play("open"); });
            animator.Play("open");
            return chest;
        };
        add_chest(2.5f, 0.5f);
        auto middle_chest = add_chest(5.0f, 1.0f);
        // Boost linear RGB only. The two neighboring chests stay at normal brightness.
        middle_chest.get_mut<slop::SpriteRenderer>().Color = {3.0f, 3.0f, 3.0f, 1.0f};
        add_chest(7.5f, 2.0f);

        auto camera = world.entity();
        camera.ensure<slop::Transform>().Position.z = 10.0f;
        camera.ensure<slop::Camera>().SetOrthographic(11.25f, 0.1f, 100.0f);
        camera.add<slop::ActiveCamera>();

        // Anchor the strip at bottom center, 24 canvas units above the edge.
        auto strip = world.entity();
        strip.emplace<slop::Control>(slop::Control{
            .AnchorMin = {0.5f, 1.0f},
            .AnchorMax = {0.5f, 1.0f},
            .OffsetMin = {-128, -88},
            .OffsetMax = {128, -24},
        });
        strip.ensure<slop::StackLayout>().Direction = slop::LayoutDirection::HORIZONTAL;
        strip.ensure<slop::Button>().OnClick([middle_chest]() mutable {
            auto& animator = middle_chest.get_mut<slop::SpriteAnimator>();
            if (animator.IsPlaying()) {
                animator.Pause();
            } else {
                animator.Resume();
            }
        });

        glm::vec2 start_offset{};
        auto& drag = strip.ensure<slop::Draggable>();
        drag.OnDragStart(
            [&](const slop::DragEvent&) { start_offset = strip.get<slop::Control>().OffsetMin; });
        const auto move_strip = [&](const slop::DragEvent& event) {
            auto& rect = strip.get_mut<slop::Control>();
            const auto size = canvas.GetLogicalSize();
            const auto anchor = size * rect.AnchorMin;
            rect.OffsetMin = glm::clamp(start_offset + (event.Position - event.Start), -anchor,
                                        size - anchor - rect.Size);
            rect.OffsetMax = rect.OffsetMin + rect.Size;
        };
        drag.OnDrag(move_strip);
        drag.OnDragEnd(move_strip);
        drag.OnDragCancel([&](const slop::DragEvent&) {
            auto& rect = strip.get_mut<slop::Control>();
            rect.OffsetMin = start_offset;
            rect.OffsetMax = start_offset + rect.Size;
        });

        for (int i = 0; i < 4; ++i) {
            auto cell = slop::AddChild(strip);
            cell.add<slop::Control>();
            cell.emplace<slop::UIImage>(&sheet.GetSprite(5 + i, 7));
        }

        const auto draw_overlay = [&] {
            const auto& button = strip.get<slop::Button>();
            if (button.Hovered) {
                const auto& rect = strip.get<slop::Control>();
                canvas.FillRect(rect.Position, rect.Size, {1, 1, 1, button.Down ? 0.25f : 0.1f});
            }

            // Draw the selection outline over the images submitted by UIRenderSystem.
            const auto* current = middle_chest.get<slop::SpriteRenderer>().Sprite;
            for (auto child : slop::GetChildren(strip)) {
                if (child.get<slop::UIImage>().Sprite == current) {
                    const auto& cell = child.get<slop::Control>();
                    canvas.DrawRect(cell.Position, cell.Size, {1.0f, 0.65f, 0.2f, 1.0f}, 2.0f);
                }
            }
        };

        return app.Run({
            .Scene = rendering.GetScene(),
            .Canvas = &canvas,
            .DrawOverlay = draw_overlay,
        });
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
