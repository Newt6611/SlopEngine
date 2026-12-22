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
enum class Backend { SDL };

// The device must outlive all resources it creates.
class Device {
public:
    virtual ~Device() = default;

    [[nodiscard]] virtual const char* get_driver_name() const = 0;
    [[nodiscard]] virtual bool supports_shader_format(ShaderFormat format) const = 0;
    [[nodiscard]] virtual std::unique_ptr<Swapchain> create_swapchain(Window& window) = 0;
    [[nodiscard]] virtual std::unique_ptr<Sampler> create_sampler(SamplerDesc desc) = 0;
    [[nodiscard]] virtual std::unique_ptr<Texture> create_texture(TextureDesc desc) = 0;
    [[nodiscard]] virtual std::unique_ptr<VertexBuffer>
    create_vertex_buffer(std::uint32_t size) = 0;
    [[nodiscard]] virtual std::unique_ptr<IndexBuffer> create_index_buffer(std::uint32_t size) = 0;
    [[nodiscard]] virtual std::unique_ptr<TransferBuffer>
    create_transfer_buffer(std::span<const std::byte> data) = 0;
    [[nodiscard]] virtual std::unique_ptr<Shader>
    create_shader(ShaderStage stage, ShaderFormat format, std::span<const std::uint8_t> code,
                  const char* entry_point, ShaderResources resources = {}) = 0;
    [[nodiscard]] virtual std::unique_ptr<GraphicsPipeline>
    create_graphics_pipeline(const Swapchain& swapchain, const Shader& vertex_shader,
                             const Shader& fragment_shader, VertexLayout layout,
                             GraphicsPipelineState state = {}) = 0;
    [[nodiscard]] virtual std::unique_ptr<CommandBuffer> create_command_buffer() = 0;
};

[[nodiscard]] std::unique_ptr<Device> create_device(Backend backend);

} // namespace slop
