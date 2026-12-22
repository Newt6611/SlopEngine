#pragma once

#include <string>

namespace slop {

struct window_config {
    std::string title;
    int width;
    int height;
    bool resizable;
};

class Window {
public:
    virtual ~Window() = default;

    virtual void poll_events() = 0;
    [[nodiscard]] virtual bool should_close() const = 0;
    [[nodiscard]] virtual int get_width() const = 0;
    [[nodiscard]] virtual int get_height() const = 0;
};

} // namespace slop
