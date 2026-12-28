#pragma once

#include "engine/rhi/command_buffer.h"

#include <cstdint>

struct SDL_GPUTexture;
struct SDL_GPUCommandBuffer;

namespace slop {

class SDLDevice;

class SDLCommandBuffer final : public CommandBuffer {
public:
    explicit SDLCommandBuffer(SDLDevice& device);
    ~SDLCommandBuffer() override;

    SDLCommandBuffer(const SDLCommandBuffer&) = delete;
    SDLCommandBuffer& operator=(const SDLCommandBuffer&) = delete;

    [[nodiscard]] std::unique_ptr<CopyPass> BeginCopyPass() override;
    [[nodiscard]] TextureSize AcquireSwapchainTexture(const Swapchain& swapchain) override;
    [[nodiscard]] std::unique_ptr<RenderPass>
    BeginRenderPass(std::optional<ColorAttachment> color,
                    std::optional<DepthAttachment> depth) override;
    void PushVertexUniformData(std::uint32_t slot, std::span<const std::byte> data) override;
    void PushFragmentUniformData(std::uint32_t slot, std::span<const std::byte> data) override;
    void Submit() override;

    // Borrowed SDL handles for native passes before Submit().
    [[nodiscard]] SDL_GPUCommandBuffer* GetNativeCommandBuffer() const { return command_buffer_; }
    [[nodiscard]] SDL_GPUTexture* GetSwapchainTexture() const { return swapchain_texture_; }

private:
    SDLDevice& device_;
    SDL_GPUCommandBuffer* command_buffer_ = nullptr;
    bool pass_active_ = false;
    SDL_GPUTexture* swapchain_texture_ = nullptr;
    TextureSize size_{};
};

} // namespace slop
