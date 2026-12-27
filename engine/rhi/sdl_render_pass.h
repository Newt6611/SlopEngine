#pragma once

#include "engine/rhi/render_pass.h"
#include "engine/rhi/texture.h"

#include <optional>

struct SDL_GPURenderPass;
struct SDL_GPUTexture;
struct SDL_GPUCommandBuffer;
struct SDL_GPUColorTargetInfo;
struct SDL_GPUDepthStencilTargetInfo;

namespace slop {

class SDLDevice;

class SDLRenderPass final : public RenderPass {
public:
    SDLRenderPass(SDLDevice& device, SDL_GPUCommandBuffer* command_buffer,
                  const SDL_GPUColorTargetInfo* color_target,
                  std::optional<TextureFormat> color_format,
                  const SDL_GPUDepthStencilTargetInfo* depth_target, bool& pass_active,
                  RenderStats& stats, float aspect_ratio);

    ~SDLRenderPass() override;

    SDLRenderPass(const SDLRenderPass&) = delete;
    SDLRenderPass& operator=(const SDLRenderPass&) = delete;

    [[nodiscard]] float GetAspectRatio() const override { return aspect_ratio_; }
    void BindGraphicsPipeline(const GraphicsPipeline& pipeline) override;
    void BindVertexBuffer(const VertexBuffer& buffer) override;
    void BindIndexBuffer(const IndexBuffer& buffer) override;
    void BindFragmentSamplers(std::uint32_t first_slot,
                              std::span<const TextureBinding> bindings) override;
    void Draw(std::uint32_t vertex_count) override;
    void DrawIndexed(std::uint32_t index_count, std::uint32_t first_index = 0,
                     std::uint32_t vertex_offset = 0, std::uint32_t instance_count = 1) override;

private:
    SDLDevice& device_;
    SDL_GPURenderPass* pass_;
    bool& pass_active_;
    RenderStats& stats_;
    float aspect_ratio_;
    SDL_GPUTexture* color_texture_;
    std::optional<TextureFormat> color_format_;
    SDL_GPUTexture* depth_texture_;
    // No value means no pipeline is bound. Zero means a pipeline without vertex input.
    std::optional<std::uint32_t> vertex_stride_;
    std::uint32_t bound_vertex_bytes_ = 0;
    std::uint32_t bound_index_count_ = 0;
};

} // namespace slop
