#pragma once

#include "engine/renderer/render_pipeline.h"
#include "engine/rhi/graphics_pipeline.h"

#include <glm/mat4x4.hpp>

#include <memory>

namespace slop {

class Sampler;
class Texture;

// Vertex slot 0 holds the camera and fragment slot 0 holds the scene lights.
glm::mat4 PushMeshFrameUniforms(CommandBuffer& commands, const Camera& camera, const RenderScene& scene,
                           bool encode_srgb,
                           const glm::mat4& light_view_projection = glm::mat4{1.f});

class ForwardRenderPipeline final : public RenderPipeline {
public:
    explicit ForwardRenderPipeline(std::optional<TextureFormat> color_format = std::nullopt);
    ~ForwardRenderPipeline() override;

    void Init(RenderContext& context) override;
    [[nodiscard]] const glm::mat4& GetViewProjection() const { return view_projection_; }
    void Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                const Camera& camera) override;

private:
    struct Pipelines {
        std::unique_ptr<GraphicsPipeline> Main;
        std::unique_ptr<GraphicsPipeline> Shadow;
    };

    void RenderShadows(CommandBuffer& commands, const GraphicsPipeline& pipeline,
                       const RenderScene& scene, const glm::mat4& light_view_projection);
    void RenderMainPass(CommandBuffer& commands, const GraphicsPipeline& pipeline,
                        const RenderScene& scene, Camera camera,
                        const glm::mat4& light_view_projection);

    std::unique_ptr<Texture> white_texture_;
    std::unique_ptr<Sampler> sampler_;
    std::unique_ptr<Texture> shadow_map_;
    std::unique_ptr<Sampler> shadow_sampler_;
    std::unique_ptr<Texture> depth_texture_;
    Pipelines back_culled_;
    Pipelines two_sided_;
    std::optional<TextureFormat> color_format_;
    bool encode_srgb_ = false;
    glm::mat4 view_projection_{1.f};
    ColorAttachment background_;
};

} // namespace slop
