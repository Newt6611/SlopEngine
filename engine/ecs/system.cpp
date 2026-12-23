#include "engine/ecs/system.h"

#include "engine/core/logger.h"

namespace slop {

World& System::GetWorld() const {
    if (!world_) {
        log::Fatal("GetWorld requires a registered system. Use OnStart for initialization.");
    }
    return *world_;
}

} // namespace slop
