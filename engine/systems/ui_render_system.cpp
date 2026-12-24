#include "engine/systems/ui_render_system.h"

#include "engine/components/control.h"
#include "engine/components/label.h"
#include "engine/components/ui_image.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/systems/ui_traversal.h"

namespace slop {

namespace {

void DrawControl(Canvas2D& canvas, const Entity& entity, const Control& rect) {
    if (rect.Size.x <= 0 || rect.Size.y <= 0) {
        return;
    }
    if (entity.HasComponent<UIImage>()) {
        const auto& image = entity.GetComponent<UIImage>();
        if (image.Sprite) {
            canvas.DrawSprite(*image.Sprite, rect.Position, rect.Size, image.Color);
        } else {
            canvas.FillRect(rect.Position, rect.Size, image.Color);
        }
    }

    if (!entity.HasComponent<Label>()) {
        return;
    }
    const auto& label = entity.GetComponent<Label>();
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

void UIRenderSystem::OnUpdate(float) {
    detail::ForEachControlInPaintOrder(GetWorld(), [&](Entity entity, const Control& rect) {
        DrawControl(canvas_, entity, rect);
    });
}

} // namespace slop
