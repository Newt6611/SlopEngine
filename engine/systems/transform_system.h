#pragma once

#include "engine/ecs/system.h"

namespace slop {

class TransformSystem final : public System {
private:
    void OnUpdate(float delta_time) override;
};

} // namespace slop
