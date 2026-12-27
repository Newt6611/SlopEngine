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
#include "engine/renderer/render_pipeline.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/renderer.h"
#include "engine/renderer/sprite_pass.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>
#include <glm/common.hpp>
#include <glm/gtc/color_space.hpp>

#include <cstdint>
#include <exception>
#include <memory>
#include <span>

namespace {

class OffscreenPipeline final : public slop::RenderPipeline {
public:
    explicit OffscreenPipeline(const slop::Input& input) : input_(input) {}

    void Init(slop::RenderContext& context) override {
        scene_pass_.Init(context, format);
        const auto& vertex = context.Assets.LoadShader("fullscreen", slop::ShaderStage::VERTEX);
        constexpr slop::ShaderResources resources{.UniformBuffers = 1, .Samplers = 1};
        const auto& grayscale =
            context.Assets.LoadShader("grayscale", slop::ShaderStage::FRAGMENT, resources);
        const auto& bright =
            context.Assets.LoadShader("bright_pass", slop::ShaderStage::FRAGMENT, resources);
        bright_ = context.Device.CreateGraphicsPipeline(&context.Swapchain, vertex, bright, {});
        const auto& blur =
            context.Assets.LoadShader("blur", slop::ShaderStage::FRAGMENT, resources);
        grayscale_ =
            context.Device.CreateGraphicsPipeline(&context.Swapchain, vertex, grayscale, {});
        // The first blur pass writes to an sRGB texture. The second writes to the window.
        horizontal_ = context.Device.CreateGraphicsPipeline(nullptr, vertex, blur, {},
                                                            {.ColorFormat = format});
        vertical_ = context.Device.CreateGraphicsPipeline(&context.Swapchain, vertex, blur, {});
        sampler_ = context.Device.CreateSampler({});
    }

    void Render(slop::RenderContext& context, slop::RenderFrame& frame,
                const slop::RenderScene& scene, const slop::Camera& camera) override {
        const auto [width, height] = frame.Size;
        if (!target_ || target_->GetWidth() != width || target_->GetHeight() != height) {
            const slop::TextureDesc desc{
                .Width = width,
                .Height = height,
                .Format = format,
                .Usage = slop::TextureUsageFlags::COLOR_TARGET | slop::TextureUsageFlags::SAMPLED,
            };
            target_ = context.Device.CreateTexture(desc);
            intermediate_ = context.Device.CreateTexture(desc);
        }

        const auto clear = glm::convertSRGBToLinear(glm::vec3{0.06f, 0.08f, 0.16f});
        scene_pass_.Render(
            context, frame.Commands, scene, camera,
            {.Texture = target_.get(), .ClearColor = {clear.r, clear.g, clear.b, 1}});

        const std::uint32_t encode_srgb = !context.Swapchain.EncodesSRGB();
        if (input_.GetKeyDown(slop::Key::Q)) {
            DrawFullscreen(frame.Commands, *grayscale_, *target_, nullptr,
                           std::as_bytes(std::span{&encode_srgb, 1}));
            return;
        }

        if (!input_.GetKeyDown(slop::Key::E)) {
            // The scene is SDR, so the threshold is in the linear [0, 1] range.
            const BrightUniform bright{0.5f, encode_srgb};
            DrawFullscreen(frame.Commands, *bright_, *target_, nullptr,
                           std::as_bytes(std::span{&bright, 1}));
            return;
        }

        const BlurUniform horizontal{1.0f / width, 0.0f, 0};
        DrawFullscreen(frame.Commands, *horizontal_, *target_, intermediate_.get(),
                       std::as_bytes(std::span{&horizontal, 1}));
        const BlurUniform vertical{0.0f, 1.0f / height, encode_srgb};
        DrawFullscreen(frame.Commands, *vertical_, *intermediate_, nullptr,
                       std::as_bytes(std::span{&vertical, 1}));
    }

private:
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

    void DrawFullscreen(slop::CommandBuffer& commands, const slop::GraphicsPipeline& pipeline,
                        const slop::Texture& source, const slop::Texture* destination,
                        std::span<const std::byte> uniforms) const {
        auto pass = commands.BeginRenderPass(
            slop::ColorAttachment{.Texture = destination, .LoadOp = slop::LoadOp::DONT_CARE});
        pass->BindGraphicsPipeline(pipeline);
        const slop::TextureBinding binding{source, *sampler_};
        pass->BindFragmentSamplers(0, std::span{&binding, 1});
        commands.PushFragmentUniformData(0, uniforms);
        pass->Draw(3);
    }

    const slop::Input& input_;
    static constexpr auto format = slop::TextureFormat::RGBA8_SRGB;
    slop::SpritePass scene_pass_;
    std::unique_ptr<slop::Texture> target_;
    std::unique_ptr<slop::Texture> intermediate_;
    std::unique_ptr<slop::GraphicsPipeline> bright_;
    std::unique_ptr<slop::GraphicsPipeline> grayscale_;
    std::unique_ptr<slop::GraphicsPipeline> horizontal_;
    std::unique_ptr<slop::GraphicsPipeline> vertical_;
    std::unique_ptr<slop::Sampler> sampler_;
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

int main(int, char**) {
    try {
        slop::SDLWindow window({
            .Title = "Slop Engine | Bright pass | Hold Q for grayscale or E for blur",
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
