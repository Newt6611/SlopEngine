#pragma once

#include "engine/rhi/command_buffer.h"

#include <optional>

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
    // Fixed when building the final pass. No format means the window swapchain.
    std::optional<TextureFormat> OutputFormat{};

    [[nodiscard]] bool NeedsSRGBEncoding() const {
        return !OutputFormat && !Swapchain.EncodesSRGB();
    }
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

    // Record passes for this frame. The caller owns acquisition and submission.
    virtual void Render(RenderContext& context, RenderFrame& frame, const RenderScene& scene,
                        const Camera& camera) = 0;
};

} // namespace slop
