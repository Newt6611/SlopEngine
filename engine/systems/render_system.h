#pragma once

#include "engine/components/light.h"
#include "engine/ecs/system.h"

#include <glm/mat4x4.hpp>

#include <span>
#include <vector>

namespace slop {

class Model;

struct RenderItem {
    const slop::Model& Model;
    glm::mat4 ModelToWorld;
};

// Gather scene data once per update for both the shadow and camera passes.
class RenderSystem final : public System {
public:
    [[nodiscard]] std::span<const RenderItem> GetItems() const { return items_; }
    [[nodiscard]] std::span<const PointLight> GetPointLights() const { return point_lights_; }
    [[nodiscard]] std::span<const SpotLight> GetSpotLights() const { return spot_lights_; }

private:
    void OnUpdate(float delta_time) override;

    std::vector<RenderItem> items_;
    std::vector<PointLight> point_lights_;
    std::vector<SpotLight> spot_lights_;
};

} // namespace slop
