#pragma once

#include <glm/vec2.hpp>

namespace slop {

enum class Key {
    W,
    A,
    S,
    D,
    Q,
    E,
    R,
    L,
    ENTER,
    ESCAPE,
    F6,
    SPACE,
    NUM_1,
    NUM_2,
    NUM_3,
    NUM_4,
    NUM_5,
    NUM_6,
    LEFT,
    RIGHT,
    F11,
    TAB,
    LEFT_SHIFT,
    RIGHT_SHIFT,
    UP,
    DOWN,
    BACKSPACE,
    DELETE_KEY,
    LEFT_CTRL,
    RIGHT_CTRL,
    LEFT_GUI,
    RIGHT_GUI,
    B,
    C,
    F,
    G,
    H,
    I,
    J,
    K,
    M,
    N,
    O,
    P,
    T,
    U,
    V,
    X,
    Y,
    Z,
    NUM_7,
    NUM_8,
    NUM_9,
    NUM_0
};
enum class MouseButton { LEFT, MIDDLE, RIGHT };

class Input {
public:
    virtual ~Input() = default;

    // Down is held state. Pressed and Released can both be true for a quick tap.
    [[nodiscard]] virtual bool GetKeyDown(Key key) const = 0;
    [[nodiscard]] virtual bool GetKeyPressed(Key key) const = 0;
    [[nodiscard]] virtual bool GetKeyReleased(Key key) const = 0;
    [[nodiscard]] virtual bool GetMouseButtonDown(MouseButton button) const = 0;
    [[nodiscard]] virtual bool GetMouseButtonPressed(MouseButton button) const = 0;
    [[nodiscard]] virtual bool GetMouseButtonReleased(MouseButton button) const = 0;
    // Drawable pixels from the top left, with positive Y pointing down.
    [[nodiscard]] virtual glm::vec2 GetMousePosition() const = 0;
    [[nodiscard]] virtual bool HasMouseFocus() const = 0;
    [[nodiscard]] virtual glm::vec2 GetMouseDelta() const = 0;
    // Scroll accumulated this frame. Positive Y scrolls up.
    [[nodiscard]] virtual glm::vec2 GetMouseWheelDelta() const { return {}; }
    [[nodiscard]] virtual bool IsMouseCaptured() const = 0;
    virtual void SetMouseCapture(bool enabled) = 0;
};

} // namespace slop
