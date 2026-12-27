#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace slop {

enum class Easing {
    LINEAR,
    IN_QUAD,
    OUT_QUAD,
    IN_OUT_QUAD,
    IN_CUBIC,
    OUT_CUBIC,
    IN_OUT_CUBIC,
    IN_SINE,
    OUT_SINE,
    IN_OUT_SINE,
    SMOOTHSTEP,
};

// Remap normalized segment time before interpolating the property value.
[[nodiscard]] inline float Ease(float progress, Easing curve) {
    const float t = std::clamp(progress, 0.f, 1.f);
    if (t == 0 || t == 1)
        return t;

    constexpr float pi = std::numbers::pi_v<float>;
    const float left = 1 - t;
    switch (curve) {
    case Easing::LINEAR:
        return t;
    case Easing::IN_QUAD:
        return t * t;
    case Easing::OUT_QUAD:
        return t * (2 - t);
    case Easing::IN_OUT_QUAD:
        return t < .5f ? 2 * t * t : 1 - 2 * left * left;
    case Easing::IN_CUBIC:
        return t * t * t;
    case Easing::OUT_CUBIC:
        return 1 - left * left * left;
    case Easing::IN_OUT_CUBIC:
        return t < .5f ? 4 * t * t * t : 1 - 4 * left * left * left;
    case Easing::IN_SINE:
        return 1 - std::cos(t * pi / 2);
    case Easing::OUT_SINE:
        return std::sin(t * pi / 2);
    case Easing::IN_OUT_SINE:
        return .5f - .5f * std::cos(t * pi);
    case Easing::SMOOTHSTEP:
        return t * t * (3 - 2 * t);
    }
    return t;
}

} // namespace slop
