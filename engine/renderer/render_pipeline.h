#pragma once

#include "engine/rhi/command_buffer.h"

namespace slop {

class AssetManager;
class Camera;
class Device;
struct RenderScene;

struct RenderContext {
    slop::Device& Device;
    const slop::Swapchain& Swapchain;
    AssetManager& Assets;
    CommandBuffer& Commands;
    TextureSize Size;
    bool PreviewLight;
};

class RenderPipeline {
public:
    virtual ~RenderPipeline() = default;

    // Record passes for this frame. Renderer owns acquisition and submission.
    virtual void Render(RenderContext& context, const RenderScene& scene, const Camera& camera) = 0;
};

} // namespace slop
