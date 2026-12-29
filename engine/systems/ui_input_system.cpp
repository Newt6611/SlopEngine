#include "engine/systems/ui_input_system.h"

#include "engine/assets/scene.h"
#include "engine/components/button.h"
#include "engine/components/dropdown.h"
#include "engine/components/slider.h"
#include "engine/input/input.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/systems/ui_traversal.h"

#include <algorithm>
#include <cmath>
#include <utility>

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
        if ((!entity.has<Button>() && !entity.has<Draggable>() && !entity.has<Slider>()) ||
            !IsSceneVisible(entity) || !InModal(entity, root)) {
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
    if (hit && hit->has<Slider>() && hit->get<Slider>().Disabled)
        return std::nullopt;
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
    if (slider_source_ && (!pressed_->has<Slider>() || pressed_->get<Slider>().Disabled))
        return false;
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

    world.query_builder<Slider>().each([](Slider& slider) {
        slider.Hovered = slider.Dragging = slider.Changed = slider.Committed = false;
    });

    flecs::entity popup;
    world.query_builder<Dropdown>().each([&](flecs::entity entity, Dropdown& menu) {
        menu.Changed = menu.Confirmed = false;
        if (!menu.Open)
            return;
        if (popup || !entity.has<Control>() || !entity.has<Button>() ||
            entity.get<Button>().Disabled || !IsSceneVisible(entity) ||
            !InModal(entity, modal_root_) || menu.Options.empty() || menu.RowHeight <= 0 ||
            input_.IsMouseCaptured()) {
            menu.SetOpen(false);
            return;
        }
        popup = entity;
    });
    // Consume the entire dismissal frame, even if the pointer is over another control.
    if (popup) {
        CancelPress();
        UpdateDropdown(popup, input_.HasMouseFocus() ? canvas_.ToCanvas(input_.GetMousePosition())
                                                     : std::nullopt);
        return;
    }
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
    if (hovered && hovered->has<Slider>()) {
        auto& slider = hovered->get_mut<Slider>();
        slider.Hovered = true;
        const float wheel = input_.GetMouseWheelDelta().y;
        if (!pressed_ && !down && !released && wheel != 0 && slider.WheelStep > 0) {
            const float before = slider.Value;
            slider.SetValue(before + std::copysign(slider.WheelStep, wheel));
            slider.Changed = slider.Committed = slider.Value != before;
        }
    }
    if (!pressed_ && hovered && input_.GetMouseButtonPressed(MouseButton::LEFT)) {
        pressed_ = hovered;
        slider_source_ = pressed_->has<Slider>();
        if (slider_source_)
            slider_start_ = pressed_->get<Slider>().Value;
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

    if (slider_source_) {
        auto& slider = target.get_mut<Slider>();
        const auto& rect = target.get<Control>();
        const float inset = std::max(0.f, slider.Inset);
        const float width = rect.Size.x - 2 * inset;
        if (point && width > 0) {
            const float before = slider.Value;
            const float fraction = (point->x - rect.Position.x - inset) / width;
            slider.SetValue(slider.Min + fraction * (slider.Max - slider.Min));
            slider.Changed = slider.Value != before;
        }
        slider.Dragging = !released;
        slider.Committed = released && slider.Value != slider_start_;
    }

    if (drag_source_ && UpdateDrag(target, *point, released)) {
        return;
    }

    if (released) {
        pressed_.reset();
        if (target == hovered && button_source_) {
            auto& button = target.get_mut<Button>();
            button.Clicked = true;
            if (auto* menu = target.try_get_mut<Dropdown>())
                menu->SetOpen(true);
            if (auto callback = button.on_click_) {
                (*callback)();
            }
        }
    }
}

void UIInputSystem::UpdateDropdown(flecs::entity target, std::optional<glm::vec2> point) {
    auto& menu = target.get_mut<Dropdown>();
    const auto& rect = target.get<Control>();
    const int count = int(menu.Options.size());
    menu.Hovered = -1;
    if (input_.GetKeyPressed(Key::ESCAPE)) {
        menu.SetOpen(false);
        return;
    }

    auto& button = target.get_mut<Button>();
    if (point) {
        const auto local = *point - menu.RowPosition(rect, 0);
        if (local.x >= 0 && local.x < rect.Size.x) {
            if (local.y >= 0 && local.y < count * menu.RowHeight)
                menu.Hovered = int(local.y / menu.RowHeight);
            button.Hovered =
                point->y >= rect.Position.y && point->y < rect.Position.y + rect.Size.y;
        }
    }

    if (input_.GetKeyPressed(Key::TAB)) {
        const bool reverse =
            input_.GetKeyDown(Key::LEFT_SHIFT) || input_.GetKeyDown(Key::RIGHT_SHIFT);
        // Include the trigger itself (-1) in the keyboard focus cycle.
        menu.Focused = reverse ? (menu.Focused <= -1 ? count - 1 : menu.Focused - 1)
                               : (menu.Focused + 1 >= count ? -1 : menu.Focused + 1);
    }
    if (input_.GetMouseButtonPressed(MouseButton::LEFT)) {
        menu.Focused = -1;
        if (menu.Hovered < 0 && !button.Hovered) {
            menu.SetOpen(false);
            return;
        }
        menu.pressed_ = button.Hovered ? count : menu.Hovered;
    }
    const bool enter = input_.GetKeyPressed(Key::ENTER);
    const int index = enter ? menu.Focused : (button.Hovered ? count : menu.Hovered);
    if (!enter) {
        if (!input_.GetMouseButtonReleased(MouseButton::LEFT)) {
            if (!input_.GetMouseButtonDown(MouseButton::LEFT) || !input_.HasMouseFocus())
                menu.pressed_ = -1;
            button.Down = button.Hovered && menu.pressed_ == count;
            return;
        }
        const int pressed = std::exchange(menu.pressed_, -1);
        if (pressed < 0 || pressed != index)
            return;
    }
    if (index >= 0 && index < count) {
        menu.Changed = index != menu.Selected;
        menu.Selected = index;
    }
    menu.Confirmed = true;
    menu.SetOpen(false);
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
