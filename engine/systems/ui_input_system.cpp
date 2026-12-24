#include "engine/systems/ui_input_system.h"

#include "engine/components/button.h"
#include "engine/input/input.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/systems/ui_traversal.h"

#include <algorithm>
#include <cmath>

namespace slop {
namespace {

std::optional<Entity> HitTest(World& world, glm::vec2 point) {
    std::optional<Entity> hit;
    detail::ForEachControlInPaintOrder(world, [&](Entity entity, const Control& rect) {
        if (!entity.HasComponent<Button>() && !entity.HasComponent<Draggable>()) {
            return;
        }
        const auto local = point - rect.Position;
        if (local.x >= 0 && local.y >= 0 && local.x < rect.Size.x && local.y < rect.Size.y) {
            hit = entity;
        }
    });
    // Disabled buttons still block interaction with controls behind them.
    if (hit && hit->HasComponent<Button>() && hit->GetComponent<Button>().Disabled) {
        return std::nullopt;
    }
    return hit;
}

} // namespace

bool UIInputSystem::HasActivePress() const {
    if (!pressed_ || !pressed_->HasComponent<Control>()) {
        return false;
    }
    if (button_source_ &&
        (!pressed_->HasComponent<Button>() || !pressed_->GetComponent<Button>().Down ||
         pressed_->GetComponent<Button>().Disabled)) {
        return false;
    }
    return !drag_source_ ||
           (pressed_->HasComponent<Draggable>() && pressed_->GetComponent<Draggable>().tracking_);
}

void UIInputSystem::CancelPress() {
    auto target = pressed_;
    pressed_.reset();
    if (!target || !drag_source_ || !target->HasComponent<Draggable>()) {
        return;
    }
    auto& drag = target->GetComponent<Draggable>();
    drag.tracking_ = false;
    if (drag.Dragging) {
        drag.Dragging = false;
        if (auto cancel = drag.cancel_) {
            event_.Delta = {0, 0};
            (*cancel)(event_);
        }
    }
}

void UIInputSystem::OnUpdate(float) {
    auto& world = GetWorld();
    const bool active = HasActivePress();
    world.Each<Button>([](Button& button) {
        button.Hovered = button.Down = button.Pressed = button.Released = button.Clicked = false;
    });

    if (!input_.HasMouseFocus() || input_.IsMouseCaptured()) {
        CancelPress();
        return;
    }
    const auto point = canvas_.ToCanvas(input_.GetMousePosition());
    auto hovered = point ? HitTest(world, *point) : std::nullopt;
    if (hovered && hovered->HasComponent<Button>()) {
        hovered->GetComponent<Button>().Hovered = true;
    }

    const bool down = input_.GetMouseButtonDown(MouseButton::LEFT);
    const bool released = input_.GetMouseButtonReleased(MouseButton::LEFT);
    if (pressed_ && (!active || (!down && !released) ||
                     (drag_source_ && (!point || input_.GetKeyPressed(Key::ESCAPE))))) {
        CancelPress();
        return;
    }
    if (!pressed_ && hovered && input_.GetMouseButtonPressed(MouseButton::LEFT)) {
        pressed_ = hovered;
        button_source_ = pressed_->HasComponent<Button>();
        if (button_source_) {
            pressed_->GetComponent<Button>().Pressed = true;
        }
        drag_source_ = pressed_->HasComponent<Draggable>();
        if (drag_source_) {
            pressed_->GetComponent<Draggable>().tracking_ = true;
            event_ = {*point, *point, {0, 0}};
        }
    }
    if (!pressed_) {
        return;
    }

    auto target = *pressed_;
    if (button_source_) {
        auto& button = target.GetComponent<Button>();
        button.Down = down && !released;
        button.Released = released;
    }

    if (drag_source_ && UpdateDrag(target, *point, released)) {
        return;
    }

    if (released) {
        pressed_.reset();
        if (target == hovered && button_source_) {
            auto& button = target.GetComponent<Button>();
            button.Clicked = true;
            if (auto callback = button.on_click_) {
                (*callback)();
            }
        }
    }
}

bool UIInputSystem::UpdateDrag(Entity target, glm::vec2 point, bool released) {
    auto& drag = target.GetComponent<Draggable>();
    event_.Delta = point - event_.Position;
    event_.Position = point;
    const auto offset = point - event_.Start;
    const float distance = std::max(std::abs(offset.x), std::abs(offset.y));
    if (!drag.Dragging && distance > 0 && distance >= drag.Threshold) {
        drag.Dragging = true;
        if (auto start = drag.start_) {
            (*start)(event_);
        }
    }

    // A start handler may remove the component or destroy its entity.
    if (!target.HasComponent<Draggable>() || !target.GetComponent<Draggable>().tracking_) {
        pressed_.reset();
        return true;
    }
    auto& current = target.GetComponent<Draggable>();
    if (released) {
        current.tracking_ = false;
    }
    if (!current.Dragging) {
        return false;
    }
    if (released) {
        pressed_.reset();
        current.Dragging = false;
        if (auto end = current.end_) {
            (*end)(event_);
        }
    } else if (event_.Delta != glm::vec2{0}) {
        if (auto move = current.move_) {
            (*move)(event_);
        }
    }
    return true;
}

} // namespace slop
