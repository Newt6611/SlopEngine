#pragma once

#include <glm/vec2.hpp>

namespace slop {

enum class Key { W, A, S, D, Q, E, R, L };
enum class MouseButton { LEFT, MIDDLE, RIGHT };

class Input {
public:
    virtual ~Input() = default;

    [[nodiscard]] virtual bool GetKeyDown(Key key) const = 0;
    [[nodiscard]] virtual bool GetMouseButtonDown(MouseButton button) const = 0;
    [[nodiscard]] virtual glm::vec2 GetMouseDelta() const = 0;
    [[nodiscard]] virtual bool IsMouseCaptured() const = 0;
    virtual void SetMouseCapture(bool enabled) = 0;
};

} // namespace slop
