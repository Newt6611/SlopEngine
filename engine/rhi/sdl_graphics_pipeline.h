#pragma once

#include "engine/rhi/graphics_pipeline.h"
#include "engine/rhi/texture.h"

#include <optional>

struct SDL_GPUGraphicsPipeline;

namespace slop {

class SDLDevice;
class SDLShader;
class SDLSwapchain;

class SDLGraphicsPipeline final : public GraphicsPipeline {
public:
    SDLGraphicsPipeline(SDLDevice& device, const SDLSwapchain& swapchain,
                        const SDLShader& vertex_shader, const SDLShader& fragment_shader,
                        VertexLayout layout, std::optional<TextureFormat> depth_format);
    ~SDLGraphicsPipeline() override;

    SDLGraphicsPipeline(const SDLGraphicsPipeline&) = delete;
    SDLGraphicsPipeline& operator=(const SDLGraphicsPipeline&) = delete;

    [[nodiscard]] bool has_depth() const { return has_depth_; }
    [[nodiscard]] std::uint32_t get_vertex_stride() const { return vertex_stride_; }
    [[nodiscard]] SDL_GPUGraphicsPipeline* get_native_pipeline() const { return pipeline_; }

    [[nodiscard]] const SDLDevice& get_device() const { return device_; }

private:
    SDLDevice& device_;
    std::uint32_t vertex_stride_;
    bool has_depth_;
    SDL_GPUGraphicsPipeline* pipeline_ = nullptr;
};

} // namespace slop
