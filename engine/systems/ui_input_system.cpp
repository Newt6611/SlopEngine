#include "engine/systems/ui_input_system.h"

#include "engine/components/button.h"
#include "engine/input/input.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/systems/ui_traversal.h"

namespace slop {

namespace {

bool HasActivePress(const Entity& entity) {
    if (!entity.HasComponent<Button>() || !entity.HasComponent<Control>()) {
        return false;
    }
    const auto& button = entity.GetComponent<Button>();
    return button.Down && !button.Disabled;
}

} // namespace

void UIInputSystem::OnUpdate(float) {
    auto& world = GetWorld();
    const bool focused = input_.HasMouseFocus() && !input_.IsMouseCaptured();
    if (!focused || (pressed_ && !HasActivePress(*pressed_))) {
        pressed_.reset();
    }
    world.Each<Button>([](Button& button) {
        button.Hovered = button.Down = button.Pressed = button.Released = button.Clicked = false;
    });
    if (!focused) {
        return;
    }

    std::optional<Entity> hovered;
    if (const auto point = canvas_.ToCanvas(input_.GetMousePosition())) {
        detail::ForEachControlInPaintOrder(world, [&](Entity entity, const Control& rect) {
            if (!entity.HasComponent<Button>()) {
                return;
            }
            const auto local = *point - rect.Position;
            if (local.x >= 0 && local.y >= 0 && local.x < rect.Size.x && local.y < rect.Size.y) {
                hovered = entity;
            }
        });
    }
    // Disabled buttons still block clicks to buttons behind them.
    if (hovered && hovered->GetComponent<Button>().Disabled) {
        hovered.reset();
    }
    if (hovered) {
        hovered->GetComponent<Button>().Hovered = true;
    }
    if (input_.GetMouseButtonPressed(MouseButton::LEFT)) {
        pressed_ = hovered;
        if (pressed_) {
            pressed_->GetComponent<Button>().Pressed = true;
        }
    }
    if (!pressed_) {
        return;
    }

    auto& button = pressed_->GetComponent<Button>();
    button.Down = input_.GetMouseButtonDown(MouseButton::LEFT);
    if (input_.GetMouseButtonReleased(MouseButton::LEFT)) {
        button.Down = false;
        button.Released = true;
        button.Clicked = pressed_ == hovered;
        pressed_.reset();
        if (button.Clicked && button.on_click_) {
            // The handler may destroy the entity that owns it.
            auto callback = button.on_click_;
            (*callback)();
        }
    } else if (!button.Down) {
        pressed_.reset();
    }
}

} // namespace slop
