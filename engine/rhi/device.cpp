#include "engine/rhi/device.h"

#include "engine/rhi/sdl_device.h"

#include <stdexcept>

namespace slop {

std::unique_ptr<Device> create_device(Backend backend) {
    switch (backend) {
    case Backend::SDL:
        return std::make_unique<SDLDevice>();
    }
    throw std::invalid_argument("Unknown graphics backend");
}

} // namespace slop
