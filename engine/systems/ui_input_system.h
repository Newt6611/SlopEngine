#pragma once

#include "engine/ecs/phases.h"

#include "engine/components/draggable.h"
#include "engine/ecs/entity.h"

#include <optional>

namespace slop {

class World;
class Canvas2D;
class Input;

class UIInputSystem final {
public:
    UIInputSystem(const Canvas2D& canvas, const Input& input) : canvas_(canvas), input_(input) {}

private:
    friend class World;
    using Phase = phase::UIInput;
    void Update(World& world);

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
