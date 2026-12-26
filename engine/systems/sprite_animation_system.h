#pragma once

#include <flecs.h>

namespace slop {

class SpriteAnimationSystem final {
public:
    static flecs::system Register(flecs::world& ecs);

private:
    static void Update(flecs::iter& it);
};

} // namespace slop
