#pragma once

#include <flecs.h>

#include "engine/ecs/phases.h"

namespace slop {

class FlyCameraSystem final {
public:
    static void Update(flecs::world& world, float delta_time);
};

} // namespace slop
