#pragma once

#include <flecs.h>
#include <functional>
#include <glm/mat4x4.hpp>
#include <span>

#include "engine/components/label.h"
#include "engine/components/scene_2d.h"

#include "engine/ecs/phases.h"

namespace slop {

class Canvas2D;
struct Slider;
struct Control;

class UIRenderSystem final {
public:
    explicit UIRenderSystem(Canvas2D& canvas) : canvas_(canvas) {}

    void Update(flecs::world& world);
    static void DrawSlider(Canvas2D& canvas, const Control& rect, const Slider& slider);

    // Offset2D child rectangles are painted behind their parent in local space.
    void DrawPanel(flecs::entity entity, const Rectangle2D& panel, const glm::mat4& model) const;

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
