#pragma once

#include "engine/ecs/phases.h"

#include "engine/renderer/render_scene.h"

namespace slop {

class World;
class RenderSystem final {
public:
    // The next world update rebuilds this scene in place.
    [[nodiscard]] const RenderScene& GetScene() const { return scene_; }

private:
    friend class World;
    using Phase = phase::RenderExtract;
    void Update(const World& world);

    RenderScene scene_;
};

} // namespace slop
