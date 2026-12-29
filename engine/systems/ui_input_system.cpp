#include "engine/systems/ui_input_system.h"

#include "engine/assets/scene.h"
#include "engine/components/button.h"
#include "engine/input/input.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/systems/ui_traversal.h"

#include <algorithm>
#include <cmath>

namespace slop {
namespace {

bool InModal(flecs::entity entity, flecs::entity root) {
    if (!root)
        return true;
    for (auto current = entity; current; current = current.parent()) {
        if (current == root)
            return true;
    }
    return false;
}

std::optional<flecs::entity> HitTest(flecs::world& world, glm::vec2 point, flecs::entity root) {
    std::optional<flecs::entity> hit;
    detail::ForEachControlInPaintOrder(world, [&](flecs::entity entity, const Control& rect) {
        if ((!entity.has<Button>() && !entity.has<Draggable>()) || !IsSceneVisible(entity) ||
            !InModal(entity, root)) {
            return;
        }
        const auto local = point - rect.Position;
        if (local.x >= 0 && local.y >= 0 && local.x < rect.Size.x && local.y < rect.Size.y) {
            hit = entity;
        }
    });
    // Disabled buttons still block interaction with controls behind them.
    if (hit && hit->has<Button>() && hit->get<Button>().Disabled) {
        return std::nullopt;
    }
    return hit;
}

} // namespace

bool UIInputSystem::HasActivePress() const {
    if (!pressed_ || !pressed_->is_alive() || !pressed_->has<Control>() ||
        !IsSceneVisible(*pressed_) || !InModal(*pressed_, modal_root_)) {
        return false;
    }
    if (button_source_ && (!pressed_->has<Button>() || !pressed_->get<Button>().Down ||
                           pressed_->get<Button>().Disabled)) {
        return false;
    }
    return !drag_source_ || (pressed_->has<Draggable>() && pressed_->get<Draggable>().tracking_);
}

void UIInputSystem::CancelPress() {
    auto target = pressed_;
    pressed_.reset();
    if (!target || !target->is_alive() || !drag_source_ || !target->has<Draggable>()) {
        return;
    }
    auto& drag = target->get_mut<Draggable>();
    drag.tracking_ = false;
    if (drag.Dragging) {
        drag.Dragging = false;
        if (auto cancel = drag.cancel_) {
            event_.Delta = {0, 0};
            (*cancel)(event_);
        }
    }
}

void UIInputSystem::Update(flecs::world& world) {
    if (modal_root_ && (!modal_root_.is_alive() || !IsSceneVisible(modal_root_)))
        modal_root_ = {};
    const bool active = HasActivePress();
    world.query_builder<Button>().each([](Button& button) {
        button.Hovered = button.Down = button.Pressed = button.Released = button.Clicked = false;
    });

    if (!input_.HasMouseFocus() || input_.IsMouseCaptured()) {
        CancelPress();
        return;
    }
    const auto point = canvas_.ToCanvas(input_.GetMousePosition());
    auto hovered = point ? HitTest(world, *point, modal_root_) : std::nullopt;
    if (hovered && hovered->has<Button>()) {
        hovered->get_mut<Button>().Hovered = true;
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
        button_source_ = pressed_->has<Button>();
        if (button_source_) {
            pressed_->get_mut<Button>().Pressed = true;
        }
        drag_source_ = pressed_->has<Draggable>();
        if (drag_source_) {
            pressed_->get_mut<Draggable>().tracking_ = true;
            event_ = {*point, *point, {0, 0}};
        }
    }
    if (!pressed_) {
        return;
    }

    auto target = *pressed_;
    if (button_source_) {
        auto& button = target.get_mut<Button>();
        button.Down = down && !released;
        button.Released = released;
    }

    if (drag_source_ && UpdateDrag(target, *point, released)) {
        return;
    }

    if (released) {
        pressed_.reset();
        if (target == hovered && button_source_) {
            auto& button = target.get_mut<Button>();
            button.Clicked = true;
            if (auto callback = button.on_click_) {
                (*callback)();
            }
        }
    }
}

bool UIInputSystem::UpdateDrag(flecs::entity target, glm::vec2 point, bool released) {
    auto& drag = target.get_mut<Draggable>();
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
    if (!target.is_alive() || !target.has<Draggable>() || !target.get<Draggable>().tracking_) {
        pressed_.reset();
        return true;
    }
    auto& current = target.get_mut<Draggable>();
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
