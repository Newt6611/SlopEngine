#pragma once

#include "engine/rhi/render_pass.h"

#include <vector>

namespace slop {

// The caller owns the resources. Each binding's index is its fragment sampler slot.
struct Material {
    const GraphicsPipeline& pipeline;
    std::vector<TextureBinding> textures;

    void bind(RenderPass& pass) const;
};

} // namespace slop
