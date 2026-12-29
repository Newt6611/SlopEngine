#pragma once

#include <flecs.h>
#include <functional>
#include <span>

#include "engine/components/label.h"
#include "engine/components/scene_2d.h"

#include "engine/ecs/phases.h"

namespace slop {

class Canvas2D;

class UIRenderSystem final {
public:
    explicit UIRenderSystem(Canvas2D& canvas) : canvas_(canvas) {}

    void Update(flecs::world& world);

    // Draw authored buttons at a specific point in a canvas overlay, in the supplied order.
    using ResolveLabel = std::function<Label(const Text2D&, float pixel_size)>;
    void DrawButtons(std::span<const flecs::entity> buttons, float pixels_per_unit,
                     const ResolveLabel& resolve) const;
    void DrawText(const Text2D& text, glm::vec2 anchor, float pixels_per_unit,
                  const ResolveLabel& resolve) const;

private:
    Canvas2D& canvas_;
};

} // namespace slop
