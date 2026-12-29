#pragma once

#include "engine/ecs/phases.h"

#include "engine/components/draggable.h"
#include <flecs.h>

#include <optional>

namespace slop {

class Canvas2D;
class Input;

class UIInputSystem final {
public:
    UIInputSystem(const Canvas2D& canvas, const Input& input) : canvas_(canvas), input_(input) {}

    // Restrict pointer input to this subtree. Pass an empty entity to restore all controls.
    void SetModalRoot(flecs::entity root) { modal_root_ = root; }
    void Update(flecs::world& world);

private:
    bool HasActivePress() const;
    void CancelPress();
    void UpdateDropdown(flecs::entity target, std::optional<glm::vec2> point);
    bool UpdateDrag(flecs::entity target, glm::vec2 point, bool released);

    const Canvas2D& canvas_;
    const Input& input_;
    flecs::entity modal_root_;
    std::optional<flecs::entity> pressed_;
    bool button_source_ = false;
    bool slider_source_ = false;
    float slider_start_ = 0;
    bool drag_source_ = false;
    DragEvent event_{};
};

} // namespace slop
