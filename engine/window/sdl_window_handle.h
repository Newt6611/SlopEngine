#pragma once

struct SDL_Window;

namespace slop {

// Optional capability for consumers that require a borrowed SDL_Window.
class SDLHandleProvider {
public:
    virtual ~SDLHandleProvider() = default;
    [[nodiscard]] virtual SDL_Window* GetNativeWindow() const = 0;
};

} // namespace slop
