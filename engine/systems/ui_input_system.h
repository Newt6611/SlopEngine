#pragma once

#include "engine/components/draggable.h"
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

    bool HasActivePress() const;
    void CancelPress();
    bool UpdateDrag(Entity target, glm::vec2 point, bool released);

    const Canvas2D& canvas_;
    const Input& input_;
    std::optional<Entity> pressed_;
    bool button_source_ = false;
    bool drag_source_ = false;
    DragEvent event_{};
};

} // namespace slop
