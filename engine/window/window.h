#pragma once

#include <glm/vec2.hpp>

#include <memory>
#include <string>

namespace slop {

struct WindowConfig {
    std::string Title;
    int Width;
    int Height;
    bool Resizable;
    bool HighPixelDensity = false;
};

class Window {
public:
    virtual ~Window() = default;

    virtual void PollEvents() = 0;
    [[nodiscard]] virtual bool ShouldClose() const = 0;
    [[nodiscard]] virtual int GetWidth() const = 0;
    [[nodiscard]] virtual int GetHeight() const = 0;
    [[nodiscard]] virtual glm::ivec2 GetDrawableSize() const = 0;
    [[nodiscard]] virtual bool IsMinimized() const = 0;

    // The returned CAMetalLayer keeps its backing view alive until the last reference
    // is released. Windows without Metal support return an empty handle.
    [[nodiscard]] virtual std::shared_ptr<void> CreateMetalLayer() { return {}; }
#ifdef _WIN32
    struct Win32Surface {
        void* Instance;
        void* Handle;
    };
    [[nodiscard]] virtual Win32Surface GetWin32Surface() const { return {}; }
#endif
};

} // namespace slop
