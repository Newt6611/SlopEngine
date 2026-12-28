#include "engine/input/sdl_input.h"

#include "engine/core/logger.h"
#include "engine/window/sdl_window.h"

#ifdef SLOP_DEBUG_OVERLAY
#include "engine/debug/debug_overlay.h"
#endif

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>

#include <array>
#include <utility>

namespace slop {

namespace {

SDL_Scancode Scancode(Key key) {
    constexpr std::array codes{SDL_SCANCODE_W,      SDL_SCANCODE_A,  SDL_SCANCODE_S,
                               SDL_SCANCODE_D,      SDL_SCANCODE_Q,  SDL_SCANCODE_E,
                               SDL_SCANCODE_R,      SDL_SCANCODE_L,  SDL_SCANCODE_RETURN,
                               SDL_SCANCODE_ESCAPE, SDL_SCANCODE_F6, SDL_SCANCODE_SPACE,
                               SDL_SCANCODE_1,      SDL_SCANCODE_2,  SDL_SCANCODE_3,
                               SDL_SCANCODE_4,      SDL_SCANCODE_5,  SDL_SCANCODE_6};
    return codes.at(std::to_underlying(key));
}

std::uint32_t ButtonMask(MouseButton button) {
    constexpr std::array masks{SDL_BUTTON_LMASK, SDL_BUTTON_MMASK, SDL_BUTTON_RMASK};
    return masks.at(std::to_underlying(button));
}

} // namespace

SDLInput::~SDLInput() { SetMouseCapture(false); }

void SDLInput::Update() {
    const auto clear_edges = [&] {
        keys_pressed_.reset();
        keys_released_.reset();
        buttons_pressed_ = 0;
        buttons_released_ = 0;
        wheel_delta_ = {};
    };
    clear_edges();
    auto* window = window_.GetNativeWindow();
    const bool had_focus = focused_;
    focused_ = SDL_GetKeyboardFocus() == window;
    bool lost_focus = false;
    for (const auto& event : window_.input_events_) {
        switch (event.type) {
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            lost_focus = true;
            focused_ = false;
            clear_edges();
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            focused_ = true;
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (focused_ && !event.key.repeat) {
                auto& edges = event.type == SDL_EVENT_KEY_DOWN ? keys_pressed_ : keys_released_;
                edges.set(event.key.scancode);
            }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            if (focused_) {
                const auto& wheel = event.wheel;
                const float sign = wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1.f : 1.f;
                wheel_delta_ += glm::vec2{wheel.x, wheel.y} * sign;
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (focused_ && event.button.button >= SDL_BUTTON_LEFT &&
                event.button.button <= SDL_BUTTON_RIGHT) {
                auto& edges = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? buttons_pressed_
                                                                        : buttons_released_;
                edges |= SDL_BUTTON_MASK(event.button.button);
            }
            break;
        }
    }

    // SDL consumes relative motion on read. Share one sample across the frame.
    SDL_GetRelativeMouseState(&mouse_delta_.x, &mouse_delta_.y);
    if (!focused_ || !had_focus || lost_focus) {
        mouse_delta_ = {};
    }
    if (!focused_ || lost_focus) {
        SetMouseCapture(false);
    }

    glm::vec2 cursor{};
    const auto buttons = SDL_GetMouseState(&cursor.x, &cursor.y);
    buttons_ = focused_ ? buttons : 0;
    const glm::vec2 logical{window_.GetWidth(), window_.GetHeight()};
    const glm::vec2 drawable = window_.GetDrawableSize();
    mouse_focus_ = focused_ && SDL_GetMouseFocus() == window && !IsMouseCaptured() &&
                   logical.x > 0 && logical.y > 0 && drawable.x > 0 && drawable.y > 0;
#ifdef SLOP_DEBUG_OVERLAY
    if (window_.overlay_ && window_.overlay_->CapturesMouse()) {
        buttons_ = buttons_pressed_ = buttons_released_ = 0;
        mouse_delta_ = {};
        mouse_focus_ = false;
    }
    if (window_.overlay_ && window_.overlay_->CapturesKeyboard()) {
        keys_pressed_.reset();
        keys_released_.reset();
    }
#endif
    mouse_position_ = mouse_focus_ ? cursor * (drawable / logical) : glm::vec2{};
}

bool SDLInput::GetKeyDown(Key key) const {
#ifdef SLOP_DEBUG_OVERLAY
    if (window_.overlay_ && window_.overlay_->CapturesKeyboard())
        return false;
#endif
    return focused_ && SDL_GetKeyboardState(nullptr)[Scancode(key)];
}

bool SDLInput::GetKeyPressed(Key key) const { return keys_pressed_.test(Scancode(key)); }
bool SDLInput::GetKeyReleased(Key key) const { return keys_released_.test(Scancode(key)); }

bool SDLInput::GetMouseButtonDown(MouseButton button) const {
    return (buttons_ & ButtonMask(button)) != 0;
}

bool SDLInput::GetMouseButtonPressed(MouseButton button) const {
    return (buttons_pressed_ & ButtonMask(button)) != 0;
}

bool SDLInput::GetMouseButtonReleased(MouseButton button) const {
    return (buttons_released_ & ButtonMask(button)) != 0;
}

bool SDLInput::IsMouseCaptured() const {
    return SDL_GetWindowRelativeMouseMode(window_.GetNativeWindow());
}

void SDLInput::SetMouseCapture(bool enabled) {
    if (enabled == IsMouseCaptured() || (enabled && !focused_)) {
        return;
    }
    if (!SDL_SetWindowRelativeMouseMode(window_.GetNativeWindow(), enabled)) {
        log::Warn("Cannot change relative mouse mode: {}", SDL_GetError());
    }
}

} // namespace slop
