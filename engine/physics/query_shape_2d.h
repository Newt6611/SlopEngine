#pragma once

#include <box2d/box2d.h>
#include <glm/vec2.hpp>

#include <cmath>
#include <optional>

namespace slop::detail {

inline std::optional<b2ShapeProxy> CircleProxy(float radius) {
    if (!(radius > 0) || !std::isfinite(radius))
        return std::nullopt;
    const b2Vec2 center{};
    return b2MakeProxy(&center, 1, radius);
}

inline std::optional<b2ShapeProxy> BoxProxy(glm::vec2 size) {
    const auto half = size * .5f;
    if (!(half.x > 0 && half.y > 0) || !std::isfinite(half.x) || !std::isfinite(half.y))
        return std::nullopt;
    const auto box = b2MakeBox(half.x, half.y);
    return b2MakeProxy(box.vertices, box.count, 0);
}

} // namespace slop::detail
