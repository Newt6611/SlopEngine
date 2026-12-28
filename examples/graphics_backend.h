#pragma once

#include "engine/rhi/device.h"

#include <string_view>

namespace slop::examples {

[[nodiscard]] inline Backend SelectGraphicsBackend(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::string_view(argv[i]) == "--sdl")
            return Backend::SDL;
    }
    // Dawn swapchains currently require Metal.
#ifdef __APPLE__
    return Backend::Dawn;
#else
    return Backend::SDL;
#endif
}

} // namespace slop::examples
