#include "engine/window/sdl_window.h"

#include <SDL3/SDL.h>

#include <stdexcept>
#include <string>

namespace slop {

SDLWindow::SDLWindow(const window_config& config) : width_(config.width), height_(config.height) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        const std::string error = SDL_GetError();
        SDL_Quit();
        throw std::runtime_error("SDL video initialization failed: " + error);
    }

    const SDL_WindowFlags flags = config.resizable ? SDL_WINDOW_RESIZABLE : 0;
    window_ = SDL_CreateWindow(config.title.c_str(), width_, height_, flags);
    if (!window_) {
        const std::string error = SDL_GetError();
        SDL_Quit();
        throw std::runtime_error("Window creation failed: " + error);
    }

    SDL_GetWindowSize(window_, &width_, &height_);
}

SDLWindow::~SDLWindow() {
    SDL_DestroyWindow(window_);
    // The sandbox's only window owns SDL for its entire lifetime.
    SDL_Quit();
}

void SDLWindow::poll_events() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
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
}

bool SDLWindow::should_close() const { return should_close_; }

int SDLWindow::get_width() const { return width_; }

int SDLWindow::get_height() const { return height_; }

} // namespace slop
