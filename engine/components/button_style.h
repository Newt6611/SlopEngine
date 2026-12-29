#pragma once

#include "engine/components/button.h"
#include "engine/components/scene_2d.h"

namespace slop {

// Rectangle2D supplies the resting colors and geometry. Interaction never edits the source.
struct ButtonStyle {
    glm::vec4 HoverColor{.45f, .45f, .45f, 1};
    glm::vec4 HoverBorderColor{1};
    glm::vec4 PressedColor{.2f, .2f, .2f, 1};
    glm::vec4 PressedBorderColor{1};
    glm::vec4 DisabledColor{.1f, .1f, .1f, 1};
    glm::vec4 DisabledBorderColor{.2f, .2f, .2f, 1};

    bool UseHoverTextColor = false;
    glm::vec4 HoverTextColor{1};

    [[nodiscard]] glm::vec4 ResolveTextColor(const Text2D& text, const Button& button) const {
        return UseHoverTextColor && button.Hovered && !button.Disabled ? HoverTextColor : text.Color;
    }

    [[nodiscard]] Rectangle2D Resolve(Rectangle2D rect, const Button& button) const {
        if (button.Disabled) {
            rect.Color = DisabledColor;
            rect.BorderColor = DisabledBorderColor;
        } else if (button.Hovered && button.Down) {
            rect.Color = PressedColor;
            rect.BorderColor = PressedBorderColor;
        } else if (button.Hovered) {
            rect.Color = HoverColor;
            rect.BorderColor = HoverBorderColor;
        }
        return rect;
    }
};

} // namespace slop
