#pragma once

#include "engine/renderer/render_pipeline.h"

#include <glm/vec3.hpp>

namespace slop {

class RenderPipeline2D final : public RenderPipeline {
public:
    explicit RenderPipeline2D(glm::vec3 background_srgb = {0.06f, 0.08f, 0.16f})
        : background_srgb_(background_srgb) {}

    void Init(RenderContext& context) override;
    void Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                const Camera& camera) override;

private:
    glm::vec3 background_srgb_;
    ColorAttachment background_;
};

} // namespace slop
