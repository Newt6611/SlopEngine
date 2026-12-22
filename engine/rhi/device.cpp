#include "engine/rhi/device.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"

namespace slop {

std::unique_ptr<Device> create_device(Backend backend) {
    switch (backend) {
    case Backend::SDL:
        return std::make_unique<SDLDevice>();
    }
    log::fatal("Unknown graphics backend");
}

} // namespace slop
