#pragma once

#include "engine/ecs/entity.h"
#include "engine/ecs/system.h"

#include <optional>

namespace slop {

class Canvas2D;
class Input;

class UIInputSystem final : public System {
public:
    UIInputSystem(const Canvas2D& canvas, const Input& input) : canvas_(canvas), input_(input) {}

private:
    void OnUpdate(float delta_time) override;

    const Canvas2D& canvas_;
    const Input& input_;
    std::optional<Entity> pressed_;
};

} // namespace slop
