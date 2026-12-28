#pragma once

#include "engine/rhi/command_buffer.h"
#include "engine/rhi/graphics_pipeline.h"
#include "engine/rhi/index_buffer.h"
#include "engine/rhi/sampler.h"
#include "engine/rhi/shader.h"
#include "engine/rhi/swapchain.h"
#include "engine/rhi/texture.h"
#include "engine/rhi/transfer_buffer.h"
#include "engine/rhi/vertex_buffer.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace slop {

class Window;
enum class Backend { Dawn };

// The device must outlive all resources it creates.
class Device {
public:
    virtual ~Device() = default;

    [[nodiscard]] virtual const char* GetDriverName() const = 0;
    [[nodiscard]] virtual bool SupportsShaderFormat(ShaderFormat format) const = 0;
    [[nodiscard]] virtual std::unique_ptr<Swapchain> CreateSwapchain(Window& window) = 0;
    [[nodiscard]] virtual std::unique_ptr<Sampler> CreateSampler(SamplerDesc desc) = 0;
    [[nodiscard]] virtual std::unique_ptr<Texture> CreateTexture(TextureDesc desc) = 0;
    [[nodiscard]] virtual std::unique_ptr<VertexBuffer> CreateVertexBuffer(std::uint32_t size) = 0;
    [[nodiscard]] virtual std::unique_ptr<IndexBuffer> CreateIndexBuffer(std::uint32_t size) = 0;
    [[nodiscard]] virtual std::unique_ptr<TransferBuffer>
    CreateTransferBuffer(std::uint32_t size) = 0;
    [[nodiscard]] virtual std::unique_ptr<Shader>
    CreateShader(ShaderStage stage, ShaderFormat format, std::span<const std::uint8_t> code,
                 const char* entry_point, ShaderResources resources = {}) = 0;
    // Without a swapchain, set ColorFormat for offscreen color or omit it for depth only.
    [[nodiscard]] virtual std::unique_ptr<GraphicsPipeline>
    CreateGraphicsPipeline(const Swapchain* swapchain, const Shader& vertex_shader,
                           const Shader& fragment_shader, VertexLayout layout,
                           GraphicsPipelineState state = {}) = 0;
    [[nodiscard]] virtual std::unique_ptr<CommandBuffer> CreateCommandBuffer() = 0;
};

[[nodiscard]] std::unique_ptr<Device> CreateDevice(Backend backend = Backend::Dawn);

} // namespace slop
