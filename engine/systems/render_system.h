#pragma once

#include "engine/ecs/system.h"
#include "engine/renderer/render_scene.h"

namespace slop {

class RenderSystem final : public System {
public:
    // The next world update rebuilds this scene in place.
    [[nodiscard]] const RenderScene& GetScene() const { return scene_; }

private:
    void OnUpdate(float delta_time) override;

    RenderScene scene_;
};

} // namespace slop
