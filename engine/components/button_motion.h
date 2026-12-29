#pragma once

#include "engine/components/button.h"

#include <algorithm>

namespace slop {

// Visual displacement in local units, independent of layout and pointer hit testing.
struct ButtonMotion {
    float HoverY = .05f;
    float PressedY = -.05f;
    float Speed = 1.f;
    float PressedSpeed = 1.5f;
    float CurrentY = 0; // Runtime only.

    void Advance(const Button& button, float seconds) {
        const bool hovered = button.Hovered && !button.Disabled;
        const bool pressed = hovered && button.Down;
        const float target = pressed ? PressedY : hovered ? HoverY : 0.f;
        const float speed = pressed ? PressedSpeed : Speed;
        const float step = std::max(seconds, 0.f) * std::max(speed, 0.f);
        CurrentY += std::clamp(target - CurrentY, -step, step);
    }
};

} // namespace slop
