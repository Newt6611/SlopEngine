#pragma once

#include "engine/rhi/graphics_pipeline.h"
#include "engine/rhi/index_buffer.h"
#include "engine/rhi/vertex_buffer.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace slop {

class CommandBuffer;
class Device;
class RenderPass;

struct Vertex {
    glm::vec3 position;
    glm::vec3 color;
    glm::vec2 uv;
    glm::vec3 normal;

    [[nodiscard]] static VertexLayout get_layout();
};

class Mesh final {
public:
    Mesh(Device& device, std::size_t vertex_count, std::size_t index_count);

    // Record the initial geometry copy before drawing. The caller submits the commands.
    void upload(CommandBuffer& commands, std::span<const Vertex> vertices,
                std::span<const std::uint16_t> indices);

    void draw(RenderPass& pass) const;

private:
    Device& device_;
    std::unique_ptr<VertexBuffer> vertex_buffer_;
    std::unique_ptr<IndexBuffer> index_buffer_;
    std::uint32_t index_count_;
};

} // namespace slop
