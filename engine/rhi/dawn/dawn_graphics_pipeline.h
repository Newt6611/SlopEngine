#pragma once

#include "engine/rhi/graphics_pipeline.h"

#include <webgpu/webgpu_cpp.h>

#include <utility>

namespace slop {

class DawnGraphicsPipeline final : public GraphicsPipeline {
public:
    DawnGraphicsPipeline(const wgpu::Device& device, wgpu::TextureFormat format,
                         std::uint32_t stride, wgpu::RenderPipeline pipeline)
        : device_(device), format_(format), stride_(stride), pipeline_(std::move(pipeline)) {}

    [[nodiscard]] const wgpu::Device& GetDevice() const { return device_; }
    [[nodiscard]] wgpu::TextureFormat GetFormat() const { return format_; }
    [[nodiscard]] std::uint32_t GetVertexStride() const { return stride_; }
    [[nodiscard]] const wgpu::RenderPipeline& GetNativePipeline() const { return pipeline_; }

private:
    const wgpu::Device& device_;
    wgpu::TextureFormat format_;
    std::uint32_t stride_;
    wgpu::RenderPipeline pipeline_;
};

} // namespace slop
