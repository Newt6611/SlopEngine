#pragma once

#include "engine/rhi/index_buffer.h"
#include "engine/rhi/render_pass.h"
#include "engine/rhi/swapchain.h"
#include "engine/rhi/texture.h"
#include "engine/rhi/transfer_buffer.h"
#include "engine/rhi/vertex_buffer.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace slop {

class CommandBuffer {
public:
    virtual ~CommandBuffer() = default;

    // Backends must keep recorded copies valid after the source wrapper leaves scope.
    virtual void upload_to_buffer(const TransferBuffer& source,
                                  const VertexBuffer& destination) = 0;
    virtual void upload_to_buffer(const TransferBuffer& source, const IndexBuffer& destination) = 0;
    virtual void upload_to_texture(const TransferBuffer& source, const Texture& destination) = 0;
    // A minimized window can return a zero-sized frame.
    [[nodiscard]] virtual TextureSize acquire_swapchain_texture(const Swapchain& swapchain) = 0;
    // End the pass before submitting or destroying the command buffer.
    [[nodiscard]] virtual std::unique_ptr<RenderPass>
    begin_render_pass(const ColorAttachment& color,
                      std::optional<DepthAttachment> depth = std::nullopt) = 0;
    virtual void push_vertex_uniform_data(std::uint32_t slot, std::span<const std::byte> data) = 0;
    virtual void submit() = 0;
};

} // namespace slop
