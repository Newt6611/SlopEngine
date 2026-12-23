#pragma once

#include "engine/rhi/device.h"

struct SDL_GPUDevice;

namespace slop {

class SDLDevice final : public Device {
public:
    SDLDevice();
    ~SDLDevice() override;

    SDLDevice(const SDLDevice&) = delete;
    SDLDevice& operator=(const SDLDevice&) = delete;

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

    [[nodiscard]] SDL_GPUDevice* GetNativeDevice() const { return device_; }

private:
    SDL_GPUDevice* device_ = nullptr;
};

} // namespace slop
