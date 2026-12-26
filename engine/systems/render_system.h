#pragma once

#include <flecs.h>

#include "engine/renderer/render_scene.h"

namespace slop {

class World;
class RenderSystem final {
public:
    // The next world update rebuilds this scene in place.
    [[nodiscard]] const RenderScene& GetScene() const { return scene_; }

private:
    friend class World;
    flecs::system Register(flecs::world& ecs);
    void Update(const flecs::world& ecs);

    RenderScene scene_;
};

} // namespace slop
