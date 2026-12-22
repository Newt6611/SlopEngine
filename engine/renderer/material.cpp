#include "engine/renderer/material.h"

namespace slop {

void Material::Bind(RenderPass& pass) const {
    pass.BindGraphicsPipeline(Pipeline);
    pass.BindFragmentSamplers(0, Textures);
}

} // namespace slop
