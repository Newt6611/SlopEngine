#pragma once

#include "engine/renderer/render_pipeline.h"
#include "engine/rhi/graphics_pipeline.h"

#include <glm/mat4x4.hpp>

#include <memory>

namespace slop {

class Sampler;
class Texture;

class ForwardRenderPipeline final : public RenderPipeline {
public:
    ForwardRenderPipeline();
    ~ForwardRenderPipeline() override;

    void Render(RenderContext& context, const RenderScene& scene, const Camera& camera) override;

private:
    void CreateResources(RenderContext& context);
    void PreparePipelines(RenderContext& context, const RenderScene& scene);
    void RenderShadows(CommandBuffer& commands, const RenderScene& scene,
                       const glm::mat4& light_view_projection);
    void RenderMainPass(RenderContext& context, const RenderScene& scene, Camera camera,
                        const glm::mat4& light_view_projection);

    std::unique_ptr<Texture> white_texture_;
    std::unique_ptr<Sampler> sampler_;
    std::unique_ptr<Texture> shadow_map_;
    std::unique_ptr<Sampler> shadow_sampler_;
    std::unique_ptr<Texture> depth_texture_;
    std::unique_ptr<GraphicsPipeline> pipeline_;
    std::unique_ptr<GraphicsPipeline> shadow_pipeline_;
    CullMode cull_mode_ = CullMode::BACK;
    ColorAttachment background_;
};

} // namespace slop
