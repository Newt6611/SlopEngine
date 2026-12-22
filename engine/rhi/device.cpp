#include "engine/rhi/device.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"

namespace slop {

std::unique_ptr<Device> CreateDevice(Backend backend) {
    switch (backend) {
    case Backend::SDL:
        return std::make_unique<SDLDevice>();
    }
    log::Fatal("Unknown graphics backend");
}

} // namespace slop
