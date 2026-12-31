#include "engine/window/sdl_window.h"

#include "engine/core/logger.h"

#include <SDL3/SDL.h>

#include <string>

namespace slop {

SDLWindow::SDLWindow(const WindowConfig& config) : width_(config.Width), height_(config.Height) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        const std::string error = SDL_GetError();
        SDL_Quit();
        log::Fatal("SDL video initialization failed: {}", error);
    }

    SDL_WindowFlags flags = config.Resizable ? SDL_WINDOW_RESIZABLE : 0;
    if (config.HighPixelDensity)
        flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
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
}

glm::ivec2 SDLWindow::GetDrawableSize() const {
    glm::ivec2 size{};
    SDL_GetWindowSizeInPixels(window_, &size.x, &size.y);
    return size;
}

bool SDLWindow::IsMinimized() const {
    return (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) != 0;
}

#ifdef _WIN32
Window::Win32Surface SDLWindow::GetWin32Surface() const {
    const auto properties = SDL_GetWindowProperties(window_);
    return {SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_INSTANCE_POINTER, nullptr),
            SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)};
}
#endif

std::shared_ptr<void> SDLWindow::CreateMetalLayer() {
#ifdef __APPLE__
    std::shared_ptr<void> view(SDL_Metal_CreateView(window_), SDL_Metal_DestroyView);
    if (!view)
        log::Fatal("Cannot create SDL Metal view: {}", SDL_GetError());
    auto* layer = SDL_Metal_GetLayer(view.get());
    if (!layer)
        log::Fatal("Cannot get SDL Metal layer: {}", SDL_GetError());
    // The layer belongs to the view. Expose only the layer to the graphics backend.
    return {view, layer};
#else
    return {};
#endif
}

bool SDLWindow::ShouldClose() const { return should_close_; }

int SDLWindow::GetWidth() const { return width_; }

int SDLWindow::GetHeight() const { return height_; }

} // namespace slop
