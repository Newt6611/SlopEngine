#include "engine/window/sdl_window.h"

#include "engine/core/logger.h"
#ifdef SLOP_DEBUG_OVERLAY
#include "engine/debug/debug_overlay.h"
#endif
#include <SDL3/SDL.h>

#include <string>

namespace slop {

SDLWindow::SDLWindow(const WindowConfig& config) : width_(config.Width), height_(config.Height) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        const std::string error = SDL_GetError();
        SDL_Quit();
        log::Fatal("SDL video initialization failed: {}", error);
    }

    const SDL_WindowFlags flags = config.Resizable ? SDL_WINDOW_RESIZABLE : 0;
    window_ = SDL_CreateWindow(config.Title.c_str(), width_, height_, flags);
    if (!window_) {
        const std::string error = SDL_GetError();
        SDL_Quit();
        log::Fatal("Window creation failed: {}", error);
    }

    SDL_GetWindowSize(window_, &width_, &height_);
}

SDLWindow::~SDLWindow() {
    SDL_DestroyWindow(window_);
    // The sandbox's only window owns SDL for its entire lifetime.
    SDL_Quit();
}

void SDLWindow::PollEvents() {
    input_events_.clear();
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
#ifdef SLOP_DEBUG_OVERLAY
        if (overlay_)
            overlay_->ProcessEvent(event);
#endif
        switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
        case SDL_EVENT_MOUSE_WHEEL:
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
        case SDL_EVENT_WINDOW_FOCUS_LOST:
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            input_events_.push_back(event);
            break;
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            should_close_ = true;
            break;
        case SDL_EVENT_WINDOW_RESIZED:
            width_ = event.window.data1;
            height_ = event.window.data2;
            break;
        }
    }
#ifdef SLOP_DEBUG_OVERLAY
    if (overlay_)
        overlay_->BeginFrame();
#endif
}

glm::ivec2 SDLWindow::GetDrawableSize() const {
    glm::ivec2 size{};
    SDL_GetWindowSizeInPixels(window_, &size.x, &size.y);
    return size;
}

bool SDLWindow::ShouldClose() const { return should_close_; }

int SDLWindow::GetWidth() const { return width_; }

int SDLWindow::GetHeight() const { return height_; }

} // namespace slop
