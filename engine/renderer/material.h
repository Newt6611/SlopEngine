#pragma once

#include "engine/rhi/render_pass.h"

#include <vector>

namespace slop {

// The caller owns the resources. Each binding's index is its fragment sampler slot.
struct Material {
    const GraphicsPipeline& Pipeline;
    std::vector<TextureBinding> Textures;

    void Bind(RenderPass& pass) const;
};

class CommandBuffer;
class Model;
struct MaterialData;

// The forward pipeline reserves additional slots for lighting and the shadow map.
struct MeshMaterialLayout {
    std::uint32_t NormalTextureSlot;
    std::uint32_t UniformSlot;

    void Bind(CommandBuffer& commands, RenderPass& pass, const Model& model,
              const MaterialData& material, const TextureBinding& fallback) const;
};

inline constexpr MeshMaterialLayout mesh_preview_layout{.NormalTextureSlot = 1, .UniformSlot = 0};
inline constexpr MeshMaterialLayout lit_material_layout{.NormalTextureSlot = 1, .UniformSlot = 1};
inline constexpr MeshMaterialLayout forward_material_layout{.NormalTextureSlot = 2,
                                                            .UniformSlot = 1};

} // namespace slop
