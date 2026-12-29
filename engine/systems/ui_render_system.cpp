#include "engine/systems/ui_render_system.h"

#include "engine/assets/font.h"
#include "engine/assets/scene.h"
#include "engine/components/button_motion.h"
#include "engine/components/button_style.h"
#include "engine/components/control.h"
#include "engine/components/dropdown.h"
#include "engine/components/label.h"
#include "engine/components/slider.h"
#include "engine/components/ui_image.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/systems/ui_traversal.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace slop {

namespace {

void DrawControl(Canvas2D& canvas, const flecs::entity& entity, const Control& rect) {
    if (rect.Size.x <= 0 || rect.Size.y <= 0) {
        return;
    }
    if (entity.has<UIImage>()) {
        const auto& image = entity.get<UIImage>();
        if (image.Sprite) {
            canvas.DrawSprite(*image.Sprite, rect.Position, rect.Size, image.Color);
        } else {
            canvas.FillRect(rect.Position, rect.Size, image.Color);
        }
    }

    if (const auto* slider = entity.try_get<Slider>())
        UIRenderSystem::DrawSlider(canvas, rect, *slider);

    if (!entity.has<Label>()) {
        return;
    }
    const auto& label = entity.get<Label>();
    if (!label.Font || label.Text.empty() || label.Scale <= 0) {
        return;
    }
    auto anchor = rect.Position;
    if (label.Align == TextAlign::CENTER) {
        anchor.x += rect.Size.x * 0.5f;
    } else if (label.Align == TextAlign::RIGHT) {
        anchor.x += rect.Size.x;
    }
    canvas.DrawText(*label.Font, label.Text, canvas.SnapToPixel(anchor), label.Color, label.Scale,
                    label.Align, label.Wrap ? rect.Size.x : 0.0f);
}

} // namespace

void UIRenderSystem::DrawSlider(Canvas2D& canvas, const Control& rect, const Slider& slider) {
    const float inset = std::max(0.f, slider.Inset);
    const float width = rect.Size.x - 2 * inset;
    if (width <= 0 || rect.Size.y <= 0)
        return;
    const float filled = width * slider.Fraction();
    const auto center = rect.Position + glm::vec2(inset, rect.Size.y * .5f);
    if (slider.TrackHeight > 0) {
        const auto top = center - glm::vec2(0, slider.TrackHeight * .5f);
        canvas.FillRect(top, {width, slider.TrackHeight}, slider.TrackColor);
        if (filled > 0)
            canvas.FillRect(top, {filled, slider.TrackHeight}, slider.FillColor);
    }
    if (slider.ThumbRadius > 0) {
        const auto thumb = center + glm::vec2(filled, 0);
        if (slider.BorderWidth > 0)
            canvas.DrawCircle(thumb, slider.ThumbRadius + slider.BorderWidth, slider.BorderColor);
        canvas.DrawCircle(thumb, slider.ThumbRadius,
                          slider.Hovered || slider.Dragging ? slider.HoverColor : slider.FillColor);
    }
}

void UIRenderSystem::Update(flecs::world& world) {
    detail::ForEachControlInPaintOrder(world, [&](flecs::entity entity, const Control& rect) {
        if (IsSceneVisible(entity))
            DrawControl(canvas_, entity, rect);
    });
}

void UIRenderSystem::DrawText(const Text2D& text, glm::vec2 anchor, float pixels_per_unit,
                              const ResolveLabel& resolve) const {
    if (text.Size <= 0 || text.FontPath.empty())
        return;
    auto label = resolve(text, text.Size * pixels_per_unit);
    if (!label.Font || label.Text.empty() || label.Scale <= 0)
        return;
    const float width = text.WrapWidth * pixels_per_unit;
    auto position = anchor + text.Offset * glm::vec2(pixels_per_unit, -pixels_per_unit);
    if (text.Centered)
        position -= label.Font->MeasureText(label.Text, label.Scale, width) * .5f;
    position = glm::roundEven(position / label.Scale) * label.Scale;
    canvas_.DrawText(*label.Font, label.Text, position, label.Color, label.Scale, TextAlign::LEFT,
                     width);
}

void UIRenderSystem::DrawPanel(flecs::entity entity, const Rectangle2D& panel,
                               const glm::mat4& model) const {
    entity.children([&](flecs::entity child) {
        const auto* rect = child.try_get<Rectangle2D>();
        const auto* offset = child.try_get<Offset2D>();
        if (rect && offset) {
            const auto pos = offset->Position;
            canvas_.DrawRectangle(*rect, glm::translate(model, {pos.x, -pos.y, 0.f}));
        }
    });
    canvas_.DrawRectangle(panel, model);
}

void UIRenderSystem::DrawButtons(std::span<const flecs::entity> buttons, float pixels_per_unit,
                                 const ResolveLabel& resolve) const {
    flecs::entity popup;
    for (auto entity : buttons) {
        if (!IsSceneVisible(entity))
            continue;
        const auto& bounds = entity.get<Control>();
        const auto& button = entity.get<Button>();
        const auto& style = entity.get<ButtonStyle>();
        const auto panel = style.Resolve(entity.get<Rectangle2D>(), button);
        if (bounds.Size.x <= 0 || bounds.Size.y <= 0 || panel.Size.x <= 0 || panel.Size.y <= 0)
            continue;

        glm::mat4 model{1};
        model[0].x = bounds.Size.x / panel.Size.x;
        model[1].y = bounds.Size.y / panel.Size.y;
        auto center = bounds.Position + bounds.Size * .5f;
        // Move the visual only. The hit area stays fixed while the pointer hovers.
        if (auto* motion = entity.try_get<ButtonMotion>())
            center.y -= std::round(motion->CurrentY * model[1].y);
        model[3] = glm::vec4(center.x, -center.y, 0, 1);
        DrawPanel(entity, panel, model);
        const glm::vec2 scale{model[0].x, model[1].y};
        entity.children([&](flecs::entity child) {
            const auto* sprite = child.try_get<Sprite2D>();
            const auto* offset = child.try_get<Offset2D>();
            const auto* image = child.try_get<Sprite>();
            if (!sprite || !offset || !image || sprite->Color.a <= 0)
                return;
            const auto size = sprite->Size * scale;
            const auto pos = center + offset->Position * scale;
            canvas_.DrawSprite(*image, pos - size * .5f, size, sprite->Color);
        });
        if (auto* text = entity.try_get<Text2D>()) {
            const auto color = style.ResolveTextColor(*text, button);
            const auto* menu = entity.try_get<Dropdown>();
            if (menu && menu->Open)
                popup = entity;
            if (menu && menu->Selected >= 0 && menu->Selected < int(menu->Options.size())) {
                auto selected = *text;
                selected.Key.clear();
                selected.Text = menu->Options[menu->Selected];
                selected.Color = color;
                DrawText(selected, center, pixels_per_unit, resolve);
            } else if (color != text->Color) {
                auto highlighted = *text;
                highlighted.Color = color;
                DrawText(highlighted, center, pixels_per_unit, resolve);
            } else {
                DrawText(*text, center, pixels_per_unit, resolve);
            }
        }
    }
    // Rows must cover buttons later in the same paint list.
    if (!popup)
        return;
    const auto& menu = popup.get<Dropdown>();
    const auto& bounds = popup.get<Control>();
    auto text = popup.get<Text2D>();
    text.Key.clear();
    const glm::vec2 size{bounds.Size.x, menu.RowHeight};
    for (int i = 0; i < int(menu.Options.size()); ++i) {
        const auto pos = menu.RowPosition(bounds, i);
        const bool highlight = menu.Hovered == i || menu.Focused == i;
        canvas_.FillRect(pos, size, highlight ? menu.Highlight : menu.Background);
        canvas_.DrawRect(pos, size, highlight ? menu.Accent : menu.Border);
        text.Text = menu.Options[i];
        const auto label = resolve(text, text.Size * pixels_per_unit);
        if (label.Font && label.Scale > 0) {
            auto anchor =
                pos +
                glm::vec2(menu.Padding, (size.y - label.Font->GetLineHeight() * label.Scale) * .5f);
            anchor = glm::roundEven(anchor / label.Scale) * label.Scale;
            canvas_.DrawText(*label.Font, label.Text, anchor,
                             i == menu.Selected ? menu.Accent : label.Color, label.Scale);
        }
        if (i == menu.Selected && menu.Check) {
            const float side = size.y * .6875f;
            const auto center = pos + glm::vec2(size.x - menu.Padding - side * .5f, size.y * .5f);
            canvas_.DrawSprite(*menu.Check, center - side * .5f, glm::vec2(side), menu.Accent);
        }
    }
}

} // namespace slop
