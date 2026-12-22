#pragma once

#include "engine/renderer/mesh_data.h"
#include "engine/rhi/index_buffer.h"
#include "engine/rhi/vertex_buffer.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace slop {

class CopyPass;
class Device;
class RenderPass;

class Mesh final {
public:
    Mesh(Device& device, const MeshData& data);

    // Record the initial geometry copy before drawing. The caller submits the command buffer.
    void upload(CopyPass& pass, std::span<const Vertex> vertices,
                std::span<const std::uint16_t> indices);

    void bind(RenderPass& pass) const;
    [[nodiscard]] std::span<const Primitive> get_primitives() const { return primitives_; }

private:
    Device& device_;
    std::unique_ptr<VertexBuffer> vertex_buffer_;
    std::unique_ptr<IndexBuffer> index_buffer_;
    std::vector<Primitive> primitives_;
};

} // namespace slop
