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
    [[nodiscard]] virtual std::unique_ptr<CopyPass> BeginCopyPass() = 0;
    // A minimized window can return a zero-sized frame.
    [[nodiscard]] virtual TextureSize AcquireSwapchainTexture(const Swapchain& swapchain) = 0;
    [[nodiscard]] virtual std::unique_ptr<RenderPass>
    BeginRenderPass(std::optional<ColorAttachment> color,
                    std::optional<DepthAttachment> depth = std::nullopt) = 0;
    virtual void PushVertexUniformData(std::uint32_t slot, std::span<const std::byte> data) = 0;
    virtual void PushFragmentUniformData(std::uint32_t slot, std::span<const std::byte> data) = 0;
    virtual void Submit() = 0;

    [[nodiscard]] RenderStats GetRenderStats() const { return stats_; }

protected:
    RenderStats stats_{};
};

} // namespace slop
