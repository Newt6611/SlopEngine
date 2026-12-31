#pragma once

#include "engine/renderer/sprite_pass.h"
#include "engine/rhi/graphics_pipeline.h"

#include <initializer_list>
#include <span>
#include <string>

namespace slop {

// The client chooses pass order and keeps any intermediate targets it needs.
class PostProcess2D final {
public:
    enum class Output { FINAL, TEXTURE, WINDOW = FINAL };

    explicit PostProcess2D(TextureFormat format) : format_(format) {}
    void Init(RenderContext& context, SamplerDesc sampler = {});
    [[nodiscard]] std::unique_ptr<GraphicsPipeline> CreateEffect(RenderContext& context,
                                                                 const std::string& fragment,
                                                                 Output output,
                                                                 std::uint32_t inputs = 1) const;

    [[nodiscard]] TextureBinding RenderScene(RenderContext& context, RenderFrame& frame,
                                             const slop::RenderScene& scene, const Camera& camera,
                                             Color clear);
    [[nodiscard]] TextureBinding PrepareTarget(Device& device, TextureSize size,
                                               std::unique_ptr<Texture>& target) const;

    // Each effect reads textures in binding order and one fragment uniform block.
    static void Draw(CommandBuffer& commands, const GraphicsPipeline& pipeline,
                     std::initializer_list<TextureBinding> sources, const Texture* destination,
                     const auto& uniforms) {
        auto pass = commands.BeginRenderPass(
            ColorAttachment{.Texture = destination, .LoadOp = LoadOp::DONT_CARE});
        pass->BindGraphicsPipeline(pipeline);
        pass->BindFragmentSamplers(0, sources);
        commands.PushFragmentUniformData(0, std::as_bytes(std::span{&uniforms, 1}));
        pass->Draw(3);
    }

private:
    TextureFormat format_;
    SpritePass scene_pass_;
    std::unique_ptr<Texture> scene_target_;
    std::unique_ptr<Sampler> sampler_;
};

} // namespace slop
