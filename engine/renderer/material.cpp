#include "engine/renderer/material.h"

#include "engine/renderer/model.h"
#include "engine/rhi/command_buffer.h"

namespace slop {
namespace {

struct MaterialUniform {
    glm::vec4 BaseColorFactor;
    float Shininess;
    float NormalScale;
    float Padding[2]{};
};

static_assert(sizeof(MaterialUniform) == 32 && offsetof(MaterialUniform, NormalScale) == 20);

} // namespace

void Material::Bind(RenderPass& pass) const {
    pass.BindGraphicsPipeline(Pipeline);
    pass.BindFragmentSamplers(0, Textures);
}

void MeshMaterialLayout::Bind(CommandBuffer& commands, RenderPass& pass, const Model& model,
                              const MaterialData& material, const TextureBinding& fallback) const {
    const auto bind = [&](std::uint32_t slot, std::optional<std::size_t> image) {
        const TextureBinding binding{image ? model.GetTexture(*image) : fallback.Texture,
                                     fallback.Sampler};
        pass.BindFragmentSamplers(slot, std::span{&binding, 1});
    };
    bind(0, material.BaseColorImage);
    bind(NormalTextureSlot, material.NormalImage);
    const MaterialUniform surface{
        .BaseColorFactor = material.BaseColorFactor,
        .Shininess = 32.f,
        .NormalScale = material.NormalImage ? material.NormalScale : 0.f,
    };
    commands.PushFragmentUniformData(UniformSlot, std::as_bytes(std::span{&surface, 1}));
}

} // namespace slop
