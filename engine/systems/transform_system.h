#pragma once

#include <flecs.h>

namespace slop {

class TransformSystem final {
public:
    static flecs::system Register(flecs::world& ecs);
};

} // namespace slop
