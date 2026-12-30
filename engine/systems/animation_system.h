#pragma once

#include <flecs.h>

namespace slop {

class AnimationPlayer;

class AnimationSystem final {
public:
    static flecs::system Register(flecs::world& ecs);

private:
    static void Bind(flecs::entity root, AnimationPlayer& player);
    static void Dispatch(flecs::entity root, const AnimationPlayer& player, double from, double to);
    static void Apply(flecs::entity root, AnimationPlayer& player);
    static void Update(flecs::iter& it);
};

} // namespace slop
