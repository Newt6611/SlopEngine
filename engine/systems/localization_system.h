#pragma once

#include <flecs.h>

namespace slop {

class World;
class Localization;

class LocalizationSystem final {
public:
    explicit LocalizationSystem(const Localization& localization) : localization_(localization) {}

private:
    friend class World;
    flecs::system Register(flecs::world& ecs);

    const Localization& localization_;
};

} // namespace slop
