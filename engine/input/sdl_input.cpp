#include "engine/input/sdl_input.h"

#include "engine/core/logger.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>

#include <array>
#include <utility>

namespace slop {

SDLInput::~SDLInput() { SetMouseCapture(false); }

void SDLInput::Update() {
    // SDL consumes relative motion on read. Share one sample across the frame.
    const auto buttons = SDL_GetRelativeMouseState(&mouse_delta_.x, &mouse_delta_.y);
    const bool had_focus = focused_;
    focused_ = SDL_GetKeyboardFocus() == window_.GetNativeWindow();
    buttons_ = focused_ ? buttons : 0;
    if (!focused_ || !had_focus) {
        mouse_delta_ = {};
    }
    if (!focused_) {
        SetMouseCapture(false);
    }
}

bool SDLInput::GetKeyDown(Key key) const {
    constexpr std::array scancodes{SDL_SCANCODE_W, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D,
                                   SDL_SCANCODE_Q, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_L};
    return focused_ && SDL_GetKeyboardState(nullptr)[scancodes.at(std::to_underlying(key))];
}

bool SDLInput::GetMouseButtonDown(MouseButton button) const {
    constexpr std::array masks{SDL_BUTTON_LMASK, SDL_BUTTON_MMASK, SDL_BUTTON_RMASK};
    return (buttons_ & masks.at(std::to_underlying(button))) != 0;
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
