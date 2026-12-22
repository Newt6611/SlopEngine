#pragma once

#include "engine/rhi/copy_pass.h"
#include "engine/rhi/render_pass.h"
#include "engine/rhi/swapchain.h"
#include "engine/rhi/texture.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

namespace slop {

class CommandBuffer {
public:
    virtual ~CommandBuffer() = default;

    // Only one pass may be active. Destroy it before submitting or destroying its command buffer.
    [[nodiscard]] virtual std::unique_ptr<CopyPass> begin_copy_pass() = 0;
    // A minimized window can return a zero-sized frame.
    [[nodiscard]] virtual TextureSize acquire_swapchain_texture(const Swapchain& swapchain) = 0;
    [[nodiscard]] virtual std::unique_ptr<RenderPass>
    begin_render_pass(const ColorAttachment& color,
                      std::optional<DepthAttachment> depth = std::nullopt) = 0;
    virtual void push_vertex_uniform_data(std::uint32_t slot, std::span<const std::byte> data) = 0;
    virtual void push_fragment_uniform_data(std::uint32_t slot,
                                            std::span<const std::byte> data) = 0;
    virtual void submit() = 0;
};

} // namespace slop
