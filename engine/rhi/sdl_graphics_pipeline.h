#pragma once

#include "engine/rhi/graphics_pipeline.h"

struct SDL_GPUGraphicsPipeline;

namespace slop {

class SDLDevice;
class SDLShader;
class SDLSwapchain;

class SDLGraphicsPipeline final : public GraphicsPipeline {
public:
    SDLGraphicsPipeline(SDLDevice& device, const SDLSwapchain* swapchain,
                        const SDLShader& vertex_shader, const SDLShader& fragment_shader,
                        VertexLayout layout, GraphicsPipelineState state);
    ~SDLGraphicsPipeline() override;

    SDLGraphicsPipeline(const SDLGraphicsPipeline&) = delete;
    SDLGraphicsPipeline& operator=(const SDLGraphicsPipeline&) = delete;

    [[nodiscard]] bool HasColor() const { return has_color_; }
    [[nodiscard]] std::optional<TextureFormat> GetColorFormat() const { return color_format_; }
    [[nodiscard]] bool HasDepth() const { return has_depth_; }
    [[nodiscard]] std::uint32_t GetVertexStride() const { return vertex_stride_; }
    [[nodiscard]] SDL_GPUGraphicsPipeline* GetNativePipeline() const { return pipeline_; }

    [[nodiscard]] const SDLDevice& GetDevice() const { return device_; }

private:
    SDLDevice& device_;
    std::uint32_t vertex_stride_;
    bool has_color_;
    std::optional<TextureFormat> color_format_;
    bool has_depth_;
    SDL_GPUGraphicsPipeline* pipeline_ = nullptr;
};

} // namespace slop
