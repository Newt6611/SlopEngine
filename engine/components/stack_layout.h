#pragma once

namespace slop {

enum class LayoutDirection { HORIZONTAL, VERTICAL };

struct StackLayout {
    LayoutDirection Direction = LayoutDirection::VERTICAL;
    float Spacing = 0.0f;
    float Padding = 0.0f;
};

} // namespace slop
