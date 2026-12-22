#pragma once

#include <cstdint>

namespace slop {

class GraphicsPipeline;
class VertexBuffer;
class IndexBuffer;

class RenderPass {
public:
    virtual ~RenderPass() = default;

    [[nodiscard]] virtual float get_aspect_ratio() const = 0;
    virtual void bind_graphics_pipeline(const GraphicsPipeline& pipeline) = 0;
    virtual void bind_vertex_buffer(const VertexBuffer& buffer) = 0;
    virtual void bind_index_buffer(const IndexBuffer& buffer) = 0;
    virtual void draw(std::uint32_t vertex_count) = 0;
    virtual void draw_indexed(std::uint32_t index_count) = 0;
};

} // namespace slop
