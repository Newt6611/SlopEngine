#include "engine/app/app.h"
#include "engine/assets/asset_manager.h"
#include "engine/components/button.h"
#include "engine/components/control.h"
#include "engine/components/label.h"
#include "engine/components/stack_layout.h"
#include "engine/components/ui_image.h"
#include "engine/core/logger.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/input/sdl_input.h"
#include "engine/modules/modules.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/renderer.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <algorithm>
#include <exception>
#include <format>
#include <memory>
#include <utility>

namespace {

constexpr glm::vec4 mint{0.16f, 0.85f, 0.64f, 1};
constexpr glm::vec4 violet{0.48f, 0.38f, 1, 1};
constexpr glm::vec4 orange{1, 0.49f, 0.19f, 1};
constexpr glm::vec4 ink{0.006f, 0.009f, 0.025f, 1};
constexpr glm::vec4 muted{0.44f, 0.51f, 0.69f, 1};
constexpr glm::vec4 surface{0.03f, 0.042f, 0.085f, 1};
constexpr slop::StackLayout defaults{slop::LayoutDirection::HORIZONTAL, 16, 24};

} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window(
            {.Title = "Slop Engine | UI Example", .Width = 960, .Height = 600, .Resizable = true});
        slop::SDLInput input(window);
        auto device = slop::CreateDevice();
        auto swapchain = device->CreateSwapchain(window);
        slop::AssetManager assets(*device);
        auto& font = assets.LoadFont("fonts/nunito.ttf", 24);
        auto& heading = assets.LoadFont("fonts/nunito.ttf", 44);
        slop::Renderer renderer(*device, *swapchain, assets,
                                std::make_unique<slop::RenderPipeline2D>());

        slop::Canvas2D canvas({960, 600});
        slop::App app(window, input, assets, renderer);
        auto& world = app.GetWorld();
        world.emplace<slop::UIModule::Resources>(canvas, &input);
        world.import<slop::UIModule>();

        auto root = world.entity();
        root.add<slop::Control>();

        auto preview = slop::AddChild(root);
        preview.emplace<slop::Control>(
            slop::Control{.AnchorMax = {0, 0}, .OffsetMin = {40, 108}, .OffsetMax = {920, 432}});
        preview.ensure<slop::UIImage>().Color = surface;
        preview.emplace<slop::StackLayout>(defaults);
        for (auto color : {mint, violet, orange}) {
            auto item = slop::AddChild(preview);
            item.add<slop::Control>();
            item.ensure<slop::UIImage>().Color = color;
        }

        const float half_line = font.GetLineHeight() * 0.5f;
        const slop::Control caption_rect{
            .AnchorMin = {0, 0.5f},
            .AnchorMax = {1, 0.5f},
            .OffsetMin = {0, -half_line},
            .OffsetMax = {0, half_line},
        };

        auto horizontal = slop::AddChild(root);
        horizontal.emplace<slop::Control>(
            slop::Control{.AnchorMax = {0, 0}, .OffsetMin = {40, 504}, .OffsetMax = {172, 556}});
        horizontal.ensure<slop::UIImage>().Color = surface;
        horizontal.ensure<slop::Button>().OnClick([&] {
            preview.get_mut<slop::StackLayout>().Direction = slop::LayoutDirection::HORIZONTAL;
        });
        auto horizontal_text = slop::AddChild(horizontal);
        horizontal_text.emplace<slop::Control>(caption_rect);
        horizontal_text.emplace<slop::Label>(
            slop::Label{.Font = &font, .Text = "Horizontal", .Align = slop::TextAlign::CENTER});

        auto vertical = slop::AddChild(root);
        vertical.emplace<slop::Control>(
            slop::Control{.AnchorMax = {0, 0}, .OffsetMin = {176, 504}, .OffsetMax = {288, 556}});
        vertical.ensure<slop::UIImage>().Color = surface;
        vertical.ensure<slop::Button>().OnClick([&] {
            preview.get_mut<slop::StackLayout>().Direction = slop::LayoutDirection::VERTICAL;
        });
        auto vertical_text = slop::AddChild(vertical);
        vertical_text.emplace<slop::Control>(caption_rect);
        vertical_text.emplace<slop::Label>(
            slop::Label{.Font = &font, .Text = "Vertical", .Align = slop::TextAlign::CENTER});

        for (auto [x, value] : {std::pair{340.0f, &slop::StackLayout::Spacing},
                                std::pair{572.0f, &slop::StackLayout::Padding}}) {
            for (float delta : {-4.0f, 4.0f}) {
                const float left = delta < 0 ? x : x + 128;
                auto button = slop::AddChild(root);
                button.emplace<slop::Control>(slop::Control{
                    .AnchorMax = {0, 0}, .OffsetMin = {left, 504}, .OffsetMax = {left + 52, 556}});
                button.ensure<slop::UIImage>().Color = surface;
                button.ensure<slop::Button>().OnClick([&preview, value, delta] {
                    auto& field = preview.get_mut<slop::StackLayout>().*value;
                    field = std::clamp(field + delta, 0.0f, 48.0f);
                });
                auto caption = slop::AddChild(button);
                caption.emplace<slop::Control>(caption_rect);
                caption.emplace<slop::Label>(slop::Label{.Font = &font,
                                                         .Text = delta < 0 ? "-" : "+",
                                                         .Align = slop::TextAlign::CENTER});
            }
        }

        auto reset = slop::AddChild(root);
        reset.emplace<slop::Control>(
            slop::Control{.AnchorMax = {0, 0}, .OffsetMin = {804, 504}, .OffsetMax = {920, 556}});
        reset.ensure<slop::UIImage>().Color = surface;
        reset.ensure<slop::Button>().OnClick(
            [&] { preview.get_mut<slop::StackLayout>() = defaults; });
        auto reset_text = slop::AddChild(reset);
        reset_text.emplace<slop::Control>(caption_rect);
        reset_text.emplace<slop::Label>(
            slop::Label{.Font = &font, .Text = "Reset", .Align = slop::TextAlign::CENTER});

        const auto draw_overlay = [&] {
            const auto& stack = preview.get<slop::StackLayout>();
            // Manual canvas commands draw over the controls submitted by UIRenderSystem.
            int stripe = 0;
            for (auto color : {mint, violet, orange}) {
                canvas.FillRect({40 + 12 * stripe++, 46}, {8, 28}, color);
            }
            canvas.DrawText(heading, "Stack playground", {88, 36});
            canvas.DrawText(font, "Slop Engine  /  UI", {920, 48}, muted, 1,
                            slop::TextAlign::RIGHT);
            int index = 1;
            for (auto item : slop::GetChildren(preview)) {
                const auto& rect = item.get<slop::Control>();
                auto text =
                    std::format("{}   /   {:.0f} x {:.0f}", index++, rect.Size.x, rect.Size.y);
                auto center = rect.Position + rect.Size * 0.5f;
                center.y -= font.GetLineHeight() * 0.5f;
                canvas.DrawText(font, text, center, ink, 1, slop::TextAlign::CENTER);
            }
            canvas.DrawText(font, "Direction", {40, 468}, muted);
            canvas.DrawText(font, "Spacing", {340, 468}, muted);
            canvas.DrawText(font, "Padding", {572, 468}, muted);
            canvas.DrawText(font, std::format("{:.0f}", stack.Spacing), {430, 518}, mint, 1,
                            slop::TextAlign::CENTER);
            canvas.DrawText(font, std::format("{:.0f}", stack.Padding), {662, 518}, mint, 1,
                            slop::TextAlign::CENTER);
            const auto selected =
                stack.Direction == slop::LayoutDirection::HORIZONTAL ? horizontal : vertical;
            const auto& active = selected.get<slop::Control>();
            canvas.DrawRect(active.Position, active.Size, mint, 2);
            world.query_builder<slop::Control, slop::Button>().each(
                [&](const slop::Control& rect, const slop::Button& button) {
                    if (button.Hovered) {
                        canvas.FillRect(rect.Position, rect.Size,
                                        {1, 1, 1, button.Down ? 0.25f : 0.1f});
                    }
                });
        };

        world.system<>().kind<slop::phase::Overlay>().immediate().run(
            [&](flecs::iter& it) { slop::GuardCallback(it, draw_overlay); });

        return app.Run({
            .Scene = canvas.GetScene(),
            .View = canvas.GetCamera(),
            .Canvas = &canvas,
        });
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }
}
