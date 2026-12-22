#pragma once

#include "engine/input/input.h"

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

    [[nodiscard]] bool GetKeyDown(Key key) const override;
    [[nodiscard]] bool GetMouseButtonDown(MouseButton button) const override;
    [[nodiscard]] glm::vec2 GetMouseDelta() const override { return mouse_delta_; }
    [[nodiscard]] bool IsMouseCaptured() const override;
    void SetMouseCapture(bool enabled) override;

private:
    const SDLWindow& window_;
    glm::vec2 mouse_delta_{0.0f};
    std::uint32_t buttons_ = 0;
    bool focused_ = false;
};

} // namespace slop
