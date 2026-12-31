#pragma once

#include "engine/input/input.h"

#include <optional>

namespace slop::test {

class TestInput final : public Input {
public:
    glm::vec2 Pointer{};
    float Wheel = 0;
    bool Shift = false;
    std::optional<Key> KeyPress;
    bool Held = false;
    bool Press = false;
    bool Release = false;
    bool Forward = false;
    bool Look = false;
    bool Preview = false;
    bool Reset = false;
    bool Captured = false;
    glm::vec2 Delta{};

    bool GetKeyDown(Key key) const override {
        if (key == Key::LEFT_SHIFT)
            return Shift;
        return (key == Key::W && Forward) || (key == Key::L && Preview) || (key == Key::R && Reset);
    }
    bool GetKeyPressed(Key key) const override { return KeyPress == key; }
    bool GetKeyReleased(Key) const override { return false; }
    bool GetMouseButtonDown(MouseButton button) const override {
        return (Look && button == MouseButton::RIGHT) ||
               ((Press || Held) && button == MouseButton::LEFT);
    }
    bool GetMouseButtonPressed(MouseButton button) const override {
        return Press && button == MouseButton::LEFT;
    }
    bool GetMouseButtonReleased(MouseButton button) const override {
        return Release && button == MouseButton::LEFT;
    }
    glm::vec2 GetMousePosition() const override { return Pointer; }
    glm::vec2 GetMouseWheelDelta() const override { return {0, Wheel}; }
    bool HasMouseFocus() const override { return true; }
    glm::vec2 GetMouseDelta() const override { return Delta; }
    bool IsMouseCaptured() const override { return Captured; }
    void SetMouseCapture(bool captured) override { Captured = captured; }
};

} // namespace slop::test
