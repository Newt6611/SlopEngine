#pragma once

#include <cstdint>
#include <span>

namespace slop {

class GraphicsPipeline;
class VertexBuffer;
class IndexBuffer;
class Sampler;
class Texture;

enum class LoadOp { LOAD, CLEAR, DONT_CARE };
enum class StoreOp { STORE, DONT_CARE };

struct TextureBinding {
    const Texture& texture;
    const Sampler& sampler;
};

struct Color {
    float r;
    float g;
    float b;
    float a;
};

struct ColorAttachment {
    LoadOp load_op = LoadOp::CLEAR;
    StoreOp store_op = StoreOp::STORE;
    Color clear_color{0.0f, 0.0f, 0.0f, 1.0f};
};

struct DepthAttachment {
    const Texture& texture;
    LoadOp load_op = LoadOp::CLEAR;
    StoreOp store_op = StoreOp::DONT_CARE;
    float clear_depth = 1.0f;
};

class RenderPass {
public:
    virtual ~RenderPass() = default;

    [[nodiscard]] virtual float get_aspect_ratio() const = 0;
    virtual void bind_graphics_pipeline(const GraphicsPipeline& pipeline) = 0;
    virtual void bind_vertex_buffer(const VertexBuffer& buffer) = 0;
    virtual void bind_index_buffer(const IndexBuffer& buffer) = 0;
    virtual void bind_fragment_samplers(std::uint32_t first_slot,
                                        std::span<const TextureBinding> bindings) = 0;
    virtual void draw(std::uint32_t vertex_count) = 0;
    virtual void draw_indexed(std::uint32_t index_count, std::uint32_t first_index = 0,
                              std::uint32_t vertex_offset = 0,
                              std::uint32_t instance_count = 1) = 0;
};

} // namespace slop
