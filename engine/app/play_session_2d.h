#pragma once

#include "engine/assets/scene.h"
#include "engine/renderer/render_pipeline.h"

#include <memory>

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
    // OnStart may supply a pipeline. The renderer takes ownership before the first frame.
    std::unique_ptr<RenderPipeline> Pipeline{};
};
} // namespace slop
