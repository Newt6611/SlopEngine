#pragma once

#include <cstdint>
#include <span>

namespace slop {

class GraphicsPipeline;
class Buffer;
class Sampler;
class Texture;

enum class LoadOp { LOAD, CLEAR, DONT_CARE };
enum class StoreOp { STORE, DONT_CARE };

struct TextureBinding {
    const slop::Texture& Texture;
    const slop::Sampler& Sampler;
};

struct Color {
    float R;
    float G;
    float B;
    float A;
};

struct ColorAttachment {
    // A null texture uses the acquired swapchain image.
    const slop::Texture* Texture = nullptr;
    slop::LoadOp LoadOp = slop::LoadOp::CLEAR;
    slop::StoreOp StoreOp = slop::StoreOp::STORE;
    Color ClearColor{0.0f, 0.0f, 0.0f, 1.0f};
};

struct DepthAttachment {
    const slop::Texture& Texture;
    slop::LoadOp LoadOp = slop::LoadOp::CLEAR;
    slop::StoreOp StoreOp = slop::StoreOp::DONT_CARE;
    float ClearDepth = 1.0f;
};

struct RenderStats {
    std::uint32_t RenderPasses = 0;
    std::uint32_t DrawCalls = 0;
    std::uint32_t IndexedDrawCalls = 0; // Included in DrawCalls.
    std::uint64_t Triangles = 0;        // Submitted triangle lists, including instances.
};

class RenderPass {
public:
    virtual ~RenderPass() = default;

    [[nodiscard]] virtual float GetAspectRatio() const = 0;
    virtual void BindGraphicsPipeline(const GraphicsPipeline& pipeline) = 0;
    virtual void BindVertexBuffer(const Buffer& buffer) = 0;
    virtual void BindIndexBuffer(const Buffer& buffer) = 0;
    virtual void BindFragmentSamplers(std::uint32_t first_slot,
                                      std::span<const TextureBinding> bindings) = 0;
    virtual void BindFragmentTexture(std::uint32_t slot, const Texture& texture) = 0;
    virtual void Draw(std::uint32_t vertex_count) = 0;
    virtual void DrawIndexed(std::uint32_t index_count, std::uint32_t first_index = 0,
                             std::uint32_t vertex_offset = 0, std::uint32_t instance_count = 1) = 0;
};

} // namespace slop
