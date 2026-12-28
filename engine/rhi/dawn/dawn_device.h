#pragma once

#include "engine/rhi/device.h"

#include <webgpu/webgpu_cpp.h>

namespace slop {

// Borrowed encoder for native integrations. The RHI pass retains ownership.
[[nodiscard]] WGPURenderPassEncoder GetDawnRenderPass(RenderPass& pass);

class DawnDevice final : public Device {
public:
    DawnDevice();

    DawnDevice(const DawnDevice&) = delete;
    DawnDevice& operator=(const DawnDevice&) = delete;

    [[nodiscard]] const char* GetDriverName() const override;
    [[nodiscard]] bool SupportsShaderFormat(ShaderFormat format) const override;
    [[nodiscard]] std::unique_ptr<Swapchain> CreateSwapchain(Window& window) override;
    [[nodiscard]] std::unique_ptr<Sampler> CreateSampler(SamplerDesc desc) override;
    [[nodiscard]] std::unique_ptr<Texture> CreateTexture(TextureDesc desc) override;
    [[nodiscard]] std::unique_ptr<VertexBuffer> CreateVertexBuffer(std::uint32_t size) override;
    [[nodiscard]] std::unique_ptr<IndexBuffer> CreateIndexBuffer(std::uint32_t size) override;
    [[nodiscard]] std::unique_ptr<TransferBuffer> CreateTransferBuffer(std::uint32_t size) override;
    [[nodiscard]] std::unique_ptr<Shader> CreateShader(ShaderStage stage, ShaderFormat format,
                                                       std::span<const std::uint8_t> code,
                                                       const char* entry_point,
                                                       ShaderResources resources) override;
    [[nodiscard]] std::unique_ptr<GraphicsPipeline>
    CreateGraphicsPipeline(const Swapchain* swapchain, const Shader& vertex_shader,
                           const Shader& fragment_shader, VertexLayout layout,
                           GraphicsPipelineState state) override;
    [[nodiscard]] std::unique_ptr<CommandBuffer> CreateCommandBuffer() override;

private:
    // Release in reverse order, keeping the instance alive through device teardown.
    wgpu::Instance instance_;
    wgpu::Adapter adapter_;
    wgpu::Device device_;
    wgpu::Queue queue_;
    wgpu::AdapterInfo info_;
};

} // namespace slop
