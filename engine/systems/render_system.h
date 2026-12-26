#pragma once

#include "engine/renderer/render_scene.h"

namespace slop {

class World;
class RenderSystem final {
public:
    // The next world update rebuilds this scene in place.
    [[nodiscard]] const RenderScene& GetScene() const { return scene_; }

private:
    friend class World;
    void Update(const World& world);

    RenderScene scene_;
};

} // namespace slop
