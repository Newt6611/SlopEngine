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

    [[nodiscard]] std::unique_ptr<CopyPass> begin_copy_pass() override;
    [[nodiscard]] TextureSize acquire_swapchain_texture(const Swapchain& swapchain) override;
    [[nodiscard]] std::unique_ptr<RenderPass>
    begin_render_pass(const ColorAttachment& color, std::optional<DepthAttachment> depth) override;
    void push_vertex_uniform_data(std::uint32_t slot, std::span<const std::byte> data) override;
    void push_fragment_uniform_data(std::uint32_t slot, std::span<const std::byte> data) override;
    void submit() override;

private:
    SDLDevice& device_;
    SDL_GPUCommandBuffer* command_buffer_ = nullptr;
    bool pass_active_ = false;
    SDL_GPUTexture* swapchain_texture_ = nullptr;
    TextureSize size_{};
};

} // namespace slop
