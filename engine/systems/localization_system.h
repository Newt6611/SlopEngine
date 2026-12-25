#pragma once

#include "engine/ecs/system.h"

namespace slop {

class Localization;

class LocalizationSystem final : public System {
public:
    explicit LocalizationSystem(const Localization& localization) : localization_(localization) {}

private:
    void OnUpdate(float delta_time) override;

    const Localization& localization_;
};

} // namespace slop
