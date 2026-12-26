#pragma once

#include "engine/ecs/phases.h"

namespace slop {
class World;

class FlyCameraSystem final {
    friend class World;
    using Phase = phase::CameraControl;
    void Update(World& world);
};

} // namespace slop
