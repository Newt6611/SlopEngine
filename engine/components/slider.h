#pragma once

#include <algorithm>
#include <cmath>
#include <glm/vec4.hpp>

namespace slop {

// A horizontal slider. The Control is the hit area, with an inset at each end of the track.
struct Slider {
    float Min = 0;
    float Max = 1;
    float Value = 0;
    float Step = 0; // Zero allows continuous dragging.
    float WheelStep = .05f;
    float Inset = 5;
    float TrackHeight = 4;
    float ThumbRadius = 6;
    float BorderWidth = 1.5f;
    glm::vec4 TrackColor{.2f, .2f, .2f, 1};
    glm::vec4 FillColor{.3f, .6f, 1, 1};
    glm::vec4 BorderColor{0, 0, 0, 1};
    glm::vec4 HoverColor{1};
    bool Disabled = false;

    // Changed reports live edits. Committed fires on a changed release or wheel step.
    bool Hovered = false;
    bool Dragging = false;
    bool Changed = false;
    bool Committed = false;

    [[nodiscard]] float Fraction() const {
        return Max > Min ? std::clamp((Value - Min) / (Max - Min), 0.f, 1.f) : 0.f;
    }

    void SetValue(float value) {
        if (Max <= Min) {
            Value = Min;
            return;
        }
        if (Step > 0 && value > Min && value < Max)
            value = Min + std::round((value - Min) / Step) * Step;
        Value = std::clamp(value, Min, Max);
    }
};

} // namespace slop
