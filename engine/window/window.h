#pragma once

#include <string>

namespace slop {

struct WindowConfig {
    std::string Title;
    int Width;
    int Height;
    bool Resizable;
};

class Window {
public:
    virtual ~Window() = default;

    virtual void PollEvents() = 0;
    [[nodiscard]] virtual bool ShouldClose() const = 0;
    [[nodiscard]] virtual int GetWidth() const = 0;
    [[nodiscard]] virtual int GetHeight() const = 0;
};

} // namespace slop
