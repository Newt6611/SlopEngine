#pragma once

#include <flecs.h>
#include <glm/vec2.hpp>

#include "engine/ecs/phases.h"

namespace slop {

class Canvas2D;

class UILayoutSystem final {
public:
    explicit UILayoutSystem(const Canvas2D& canvas) : canvas_(canvas) {}

    void Update(flecs::world& world);
    static void Arrange(flecs::world& world, glm::vec2 canvas_size);

private:
    const Canvas2D& canvas_;
};

} // namespace slop
