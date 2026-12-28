#include "engine/rhi/device.h"

#include "engine/core/logger.h"
#include "engine/rhi/dawn/dawn_device.h"

namespace slop {

std::unique_ptr<Device> CreateDevice(Backend backend) {
    switch (backend) {
    case Backend::Dawn:
        return std::make_unique<DawnDevice>();
    }
    log::Fatal("Unknown graphics backend");
}

} // namespace slop
