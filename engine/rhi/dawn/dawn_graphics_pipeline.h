#pragma once

#include "engine/rhi/graphics_pipeline.h"
#include "engine/rhi/shader.h"

#include <webgpu/webgpu_cpp.h>

#include <utility>

namespace slop {

// Bind groups mirror the Slang register spaces.
inline constexpr std::uint32_t VertexUniformGroup = 1;
inline constexpr std::uint32_t FragmentSamplerGroup = 2;
inline constexpr std::uint32_t FragmentUniformGroup = 3;

struct DawnTargetFormats {
    wgpu::TextureFormat Color = wgpu::TextureFormat::Undefined;
    wgpu::TextureFormat Depth = wgpu::TextureFormat::Undefined;

    bool operator==(const DawnTargetFormats&) const = default;
};

struct DawnUniformLayout {
    std::uint32_t Count = 0;
    wgpu::BindGroupLayout Layout;
};

class DawnGraphicsPipeline final : public GraphicsPipeline {
public:
    DawnGraphicsPipeline(const wgpu::Device& device, DawnTargetFormats formats,
                         std::uint32_t stride, wgpu::RenderPipeline pipeline,
                         std::uint32_t vertex_uniforms, ShaderResources fragment)
        : device_(device), formats_(formats), stride_(stride), pipeline_(std::move(pipeline)),
          samplers_(fragment.Samplers), textures_(fragment.Textures) {
        if (vertex_uniforms)
            vertex_uniforms_ = {vertex_uniforms, pipeline_.GetBindGroupLayout(VertexUniformGroup)};
        if (fragment.UniformBuffers)
            fragment_uniforms_ = {fragment.UniformBuffers,
                                  pipeline_.GetBindGroupLayout(FragmentUniformGroup)};
        if (samplers_ || textures_)
            sampler_layout_ = pipeline_.GetBindGroupLayout(FragmentSamplerGroup);
    }
    const DawnUniformLayout& GetVertexUniforms() const { return vertex_uniforms_; }
    const DawnUniformLayout& GetFragmentUniforms() const { return fragment_uniforms_; }
    std::uint32_t GetTextureCount() const { return textures_; }
    std::uint32_t GetSamplerCount() const { return samplers_; }
    const wgpu::BindGroupLayout& GetSamplerLayout() const { return sampler_layout_; }

    [[nodiscard]] const wgpu::Device& GetDevice() const { return device_; }
    [[nodiscard]] DawnTargetFormats GetFormats() const { return formats_; }
    [[nodiscard]] std::uint32_t GetVertexStride() const { return stride_; }
    [[nodiscard]] const wgpu::RenderPipeline& GetNativePipeline() const { return pipeline_; }

private:
    const wgpu::Device& device_;
    DawnTargetFormats formats_;
    std::uint32_t stride_;
    wgpu::RenderPipeline pipeline_;
    std::uint32_t samplers_, textures_;
    wgpu::BindGroupLayout sampler_layout_;
    DawnUniformLayout vertex_uniforms_, fragment_uniforms_;
};

} // namespace slop
