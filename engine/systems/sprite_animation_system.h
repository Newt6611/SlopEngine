#pragma once

#include <flecs.h>

namespace slop {

class World;
class SpriteAnimationSystem final {
private:
    friend class World;
    flecs::system Register(flecs::world& ecs);
    static void Update(flecs::iter& it);
};

} // namespace slop
