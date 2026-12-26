#pragma once

#include <flecs.h>

namespace slop {

class Localization;

class LocalizationSystem final {
public:
    explicit LocalizationSystem(const Localization& localization) : localization_(localization) {}

    flecs::system Register(flecs::world& ecs);

private:
    const Localization& localization_;
};

} // namespace slop
