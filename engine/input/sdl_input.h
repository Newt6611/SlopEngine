#pragma once

#include "engine/input/input.h"

#include <SDL3/SDL_scancode.h>

#include <bitset>
#include <cstdint>

namespace slop {

class SDLWindow;

class SDLInput final : public Input {
public:
    explicit SDLInput(const SDLWindow& window) : window_(window) {}
    ~SDLInput() override;

    SDLInput(const SDLInput&) = delete;
    SDLInput& operator=(const SDLInput&) = delete;

    // Call once after polling window events.
    void Update();
    // Dismiss an overlay without passing the same press to the underlying controls.
    bool ConsumePress();

    [[nodiscard]] bool GetKeyDown(Key key) const override;
    [[nodiscard]] bool GetKeyPressed(Key key) const override;
    [[nodiscard]] bool GetKeyReleased(Key key) const override;
    [[nodiscard]] bool GetMouseButtonDown(MouseButton button) const override;
    [[nodiscard]] bool GetMouseButtonPressed(MouseButton button) const override;
    [[nodiscard]] bool GetMouseButtonReleased(MouseButton button) const override;
    [[nodiscard]] glm::vec2 GetMousePosition() const override { return mouse_position_; }
    [[nodiscard]] bool HasMouseFocus() const override { return mouse_focus_; }
    [[nodiscard]] glm::vec2 GetMouseDelta() const override { return mouse_delta_; }
    [[nodiscard]] glm::vec2 GetMouseWheelDelta() const override { return wheel_delta_; }
    [[nodiscard]] bool IsMouseCaptured() const override;
    void SetMouseCapture(bool enabled) override;

private:
    const SDLWindow& window_;
    glm::vec2 mouse_position_{0.0f};
    bool mouse_focus_ = false;
    glm::vec2 mouse_delta_{0.0f};
    glm::vec2 wheel_delta_{0.0f};
    std::bitset<SDL_SCANCODE_COUNT> keys_pressed_;
    std::bitset<SDL_SCANCODE_COUNT> keys_released_;
    std::uint32_t buttons_pressed_ = 0;
    std::uint32_t buttons_released_ = 0;
    std::uint32_t buttons_ = 0;
    bool focused_ = false;
};

} // namespace slop
