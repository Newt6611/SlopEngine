#include "engine/renderer/mesh.h"

#include "engine/rhi/copy_pass.h"
#include "engine/rhi/device.h"
#include "engine/rhi/render_pass.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace slop {

static_assert(sizeof(Vertex) == 44 && offsetof(Vertex, uv) == 24 && offsetof(Vertex, normal) == 32);

VertexLayout Vertex::get_layout() {
    // VertexLayout holds a span, so the attributes must outlive this call.
    static constexpr VertexAttribute attributes[] = {
        {0, VertexFormat::FLOAT3, offsetof(Vertex, position)},
        {1, VertexFormat::FLOAT3, offsetof(Vertex, color)},
        {2, VertexFormat::FLOAT2, offsetof(Vertex, uv)},
        {3, VertexFormat::FLOAT3, offsetof(Vertex, normal)},
    };
    return {sizeof(Vertex), attributes};
}

Mesh::Mesh(Device& device, const MeshData& data) : device_(device), primitives_(data.primitives) {
    const auto vertex_count = data.vertices.size();
    const auto index_count = data.indices.size();
    if (vertex_count == 0 || index_count == 0 || index_count % 3 != 0) {
        throw std::invalid_argument("Mesh requires vertices and complete indexed triangles");
    }
    if (vertex_count > UINT32_MAX / sizeof(Vertex) ||
        index_count > UINT32_MAX / sizeof(std::uint16_t)) {
        throw std::length_error("Mesh exceeds the RHI buffer size limit");
    }

    if (primitives_.empty()) {
        throw std::invalid_argument("Mesh requires a primitive");
    }
    for (const auto& primitive : primitives_) {
        if (primitive.index_count == 0 || primitive.index_count % 3 != 0 ||
            primitive.first_index > index_count ||
            primitive.index_count > index_count - primitive.first_index) {
            throw std::invalid_argument("Invalid primitive index range");
        }
    }
    vertex_buffer_ =
        device.create_vertex_buffer(static_cast<std::uint32_t>(vertex_count * sizeof(Vertex)));
    index_buffer_ =
        device.create_index_buffer(static_cast<std::uint32_t>(index_count * sizeof(std::uint16_t)));
}

void Mesh::upload(CopyPass& pass, std::span<const Vertex> vertices,
                  std::span<const std::uint16_t> indices) {
    if (vertices.size_bytes() != vertex_buffer_->get_size() ||
        indices.size_bytes() != index_buffer_->get_size()) {
        throw std::invalid_argument("Geometry must match the allocated mesh size");
    }
    if (std::ranges::max(indices) >= vertices.size()) {
        throw std::out_of_range("Mesh index exceeds the vertex range");
    }

    auto vertex_data = device_.create_transfer_buffer(std::as_bytes(vertices));
    auto index_data = device_.create_transfer_buffer(std::as_bytes(indices));
    pass.upload_to_buffer(*vertex_data, *vertex_buffer_);
    pass.upload_to_buffer(*index_data, *index_buffer_);
}

void Mesh::bind(RenderPass& pass) const {
    pass.bind_vertex_buffer(*vertex_buffer_);
    pass.bind_index_buffer(*index_buffer_);
}

} // namespace slop
