#pragma once

#include <flecs.h>

namespace slop {

class PhysicsSystem2D final {
public:
    static void Register(flecs::world& ecs);
};

} // namespace slop
