#pragma once

#include "engine/rhi/command_buffer.h"

namespace slop {

class AssetManager;
class Camera;
class Device;
struct RenderScene;
class SpritePass;

struct RenderContext {
    slop::Device& Device;
    const slop::Swapchain& Swapchain;
    AssetManager& Assets;
};

struct RenderFrame {
    CommandBuffer& Commands;
    TextureSize Size;
    bool PreviewLight;
    slop::SpritePass& SpritePass;
    const Texture* ColorTarget = nullptr;
};

class RenderPipeline {
public:
    virtual ~RenderPipeline() = default;

    // Renderer calls Init once before activating the pipeline.
    virtual void Init(RenderContext& context) = 0;

    // Record passes for this frame. Renderer owns acquisition and submission.
    virtual void Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                        const Camera& camera) = 0;
};

} // namespace slop
