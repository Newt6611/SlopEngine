#include "engine/renderer/material.h"

namespace slop {

void Material::bind(RenderPass& pass) const {
    pass.bind_graphics_pipeline(pipeline);
    pass.bind_fragment_samplers(0, textures);
}

} // namespace slop
