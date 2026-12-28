#pragma once

#include "engine/rhi/graphics_pipeline.h"

#include <webgpu/webgpu_cpp.h>

#include <utility>

namespace slop {

// Slang space2 holds fragment texture/sampler pairs.
inline constexpr std::uint32_t FragmentSamplerGroup = 2;

class DawnGraphicsPipeline final : public GraphicsPipeline {
public:
    DawnGraphicsPipeline(const wgpu::Device& device, wgpu::TextureFormat format,
                         std::uint32_t stride, wgpu::RenderPipeline pipeline,
                         std::uint32_t samplers)
        : device_(device), format_(format), stride_(stride), pipeline_(std::move(pipeline)),
          samplers_(samplers) {
        if (samplers_)
            sampler_layout_ = pipeline_.GetBindGroupLayout(FragmentSamplerGroup);
    }
    std::uint32_t GetSamplerCount() const { return samplers_; }
    const wgpu::BindGroupLayout& GetSamplerLayout() const { return sampler_layout_; }

    [[nodiscard]] const wgpu::Device& GetDevice() const { return device_; }
    [[nodiscard]] wgpu::TextureFormat GetFormat() const { return format_; }
    [[nodiscard]] std::uint32_t GetVertexStride() const { return stride_; }
    [[nodiscard]] const wgpu::RenderPipeline& GetNativePipeline() const { return pipeline_; }

private:
    const wgpu::Device& device_;
    wgpu::TextureFormat format_;
    std::uint32_t stride_;
    wgpu::RenderPipeline pipeline_;
    std::uint32_t samplers_;
    wgpu::BindGroupLayout sampler_layout_;
};

} // namespace slop
