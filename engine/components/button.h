#pragma once

#include <functional>
#include <memory>
#include <utility>

namespace slop {

struct Button {
    bool Disabled = false;
    using Callback = std::function<void()>;
    void OnClick(Callback callback) {
        on_click_ = callback ? std::make_shared<Callback>(std::move(callback)) : nullptr;
    }

    // UIInputSystem updates these each frame. Down lasts until release or cancellation.
    bool Hovered = false;
    bool Down = false;
    bool Pressed = false;
    bool Released = false;
    bool Clicked = false;

private:
    friend class UIInputSystem;
    std::shared_ptr<Callback> on_click_;
};

} // namespace slop
