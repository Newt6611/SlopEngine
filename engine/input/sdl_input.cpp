#include "engine/input/sdl_input.h"

#include "engine/core/logger.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>

#include <array>
#include <utility>

namespace slop {

namespace {

SDL_Scancode Scancode(Key key) {
    constexpr std::array codes{
        SDL_SCANCODE_W,      SDL_SCANCODE_A,      SDL_SCANCODE_S,         SDL_SCANCODE_D,
        SDL_SCANCODE_Q,      SDL_SCANCODE_E,      SDL_SCANCODE_R,         SDL_SCANCODE_L,
        SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_F6,        SDL_SCANCODE_SPACE,
        SDL_SCANCODE_1,      SDL_SCANCODE_2,      SDL_SCANCODE_3,         SDL_SCANCODE_4,
        SDL_SCANCODE_5,      SDL_SCANCODE_6,      SDL_SCANCODE_LEFT,      SDL_SCANCODE_RIGHT,
        SDL_SCANCODE_F11,    SDL_SCANCODE_TAB,    SDL_SCANCODE_LSHIFT,    SDL_SCANCODE_RSHIFT,
        SDL_SCANCODE_UP,     SDL_SCANCODE_DOWN,   SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_DELETE,
        SDL_SCANCODE_LCTRL,  SDL_SCANCODE_RCTRL,  SDL_SCANCODE_LGUI,      SDL_SCANCODE_RGUI,
        SDL_SCANCODE_B,      SDL_SCANCODE_C,      SDL_SCANCODE_F,         SDL_SCANCODE_G,
        SDL_SCANCODE_H,      SDL_SCANCODE_I,      SDL_SCANCODE_J,         SDL_SCANCODE_K,
        SDL_SCANCODE_M,      SDL_SCANCODE_N,      SDL_SCANCODE_O,         SDL_SCANCODE_P,
        SDL_SCANCODE_T,      SDL_SCANCODE_U,      SDL_SCANCODE_V,         SDL_SCANCODE_X,
        SDL_SCANCODE_Y,      SDL_SCANCODE_Z,      SDL_SCANCODE_7,         SDL_SCANCODE_8,
        SDL_SCANCODE_9,      SDL_SCANCODE_0};
    static_assert(codes.size() == std::to_underlying(Key::NUM_0) + 1);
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
    mouse_position_ = mouse_focus_ ? cursor * (drawable / logical) : glm::vec2{};
}

bool SDLInput::ConsumePress() {
    if (keys_pressed_.none() && buttons_pressed_ == 0)
        return false;
    keys_pressed_.reset();
    buttons_pressed_ = 0;
    return true;
}

bool SDLInput::GetKeyDown(Key key) const {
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
