#pragma once

#include "engine/assets/scene.h"

namespace slop {
class AssetManager;
struct ProjectDefinition;

// Provided when the editor plays a project's startup scene. The snapshot includes unsaved edits.
struct PlaySession2D {
    const ProjectDefinition& Project;
    AssetManager& Assets;
    SceneDefinition Scene;
    glm::ivec2 DrawableSize{};
    bool CanvasOnly = false;
    bool QuitRequested = false;
};
} // namespace slop
