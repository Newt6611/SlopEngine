#pragma once

#include <flecs.h>

#include "engine/renderer/render_scene.h"

namespace slop {

class RenderSystem final {
public:
    // The next world update rebuilds this scene in place.
    [[nodiscard]] const RenderScene& GetScene() const { return scene_; }

    flecs::system Register(flecs::world& ecs);

private:
    void Update(const flecs::world& ecs);

    RenderScene scene_;
};

} // namespace slop
