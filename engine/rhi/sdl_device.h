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

    [[nodiscard]] const char* get_driver_name() const override;
    [[nodiscard]] bool supports_shader_format(ShaderFormat format) const override;
    [[nodiscard]] std::unique_ptr<Swapchain> create_swapchain(Window& window) override;
    [[nodiscard]] std::unique_ptr<Sampler> create_sampler(SamplerDesc desc) override;
    [[nodiscard]] std::unique_ptr<Texture> create_texture(TextureDesc desc) override;
    [[nodiscard]] std::unique_ptr<VertexBuffer> create_vertex_buffer(std::uint32_t size) override;
    [[nodiscard]] std::unique_ptr<IndexBuffer> create_index_buffer(std::uint32_t size) override;
    [[nodiscard]] std::unique_ptr<TransferBuffer>
    create_transfer_buffer(std::span<const std::byte> data) override;
    [[nodiscard]] std::unique_ptr<Shader> create_shader(ShaderStage stage, ShaderFormat format,
                                                        std::span<const std::uint8_t> code,
                                                        const char* entry_point,
                                                        ShaderResources resources) override;
    [[nodiscard]] std::unique_ptr<GraphicsPipeline>
    create_graphics_pipeline(const Swapchain& swapchain, const Shader& vertex_shader,
                             const Shader& fragment_shader, VertexLayout layout,
                             GraphicsPipelineState state) override;
    [[nodiscard]] std::unique_ptr<CommandBuffer> create_command_buffer() override;

    [[nodiscard]] SDL_GPUDevice* get_native_device() const { return device_; }

private:
    SDL_GPUDevice* device_ = nullptr;
};

} // namespace slop
