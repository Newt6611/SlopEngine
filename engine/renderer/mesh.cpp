#include "engine/renderer/mesh.h"

#include "engine/rhi/device.h"
#include "engine/rhi/render_pass.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace slop {

static_assert(sizeof(Vertex) == 32 && offsetof(Vertex, uv) == 24);

VertexLayout Vertex::get_layout() {
    // VertexLayout holds a span, so the attributes must outlive this call.
    static constexpr VertexAttribute attributes[] = {
        {0, VertexFormat::FLOAT3, offsetof(Vertex, position)},
        {1, VertexFormat::FLOAT3, offsetof(Vertex, color)},
        {2, VertexFormat::FLOAT2, offsetof(Vertex, uv)},
    };
    return {sizeof(Vertex), attributes};
}

Mesh::Mesh(Device& device, std::span<const Vertex> vertices,
           std::span<const std::uint16_t> indices) {
    if (vertices.empty() || indices.empty() || indices.size() % 3 != 0) {
        throw std::invalid_argument("Mesh requires vertices and complete indexed triangles");
    }
    if (vertices.size_bytes() > UINT32_MAX || indices.size_bytes() > UINT32_MAX) {
        throw std::length_error("Mesh exceeds the RHI buffer size limit");
    }
    if (std::ranges::max(indices) >= vertices.size()) {
        throw std::out_of_range("Mesh index exceeds the vertex range");
    }

    index_count_ = static_cast<std::uint32_t>(indices.size());
    vertex_buffer_ = device.create_vertex_buffer(static_cast<std::uint32_t>(vertices.size_bytes()));
    index_buffer_ = device.create_index_buffer(static_cast<std::uint32_t>(indices.size_bytes()));

    auto vertex_data = device.create_transfer_buffer(std::as_bytes(vertices));
    auto index_data = device.create_transfer_buffer(std::as_bytes(indices));
    auto upload = device.create_command_buffer();
    upload->upload_to_buffer(*vertex_data, *vertex_buffer_);
    upload->upload_to_buffer(*index_data, *index_buffer_);
    upload->submit();
}

void Mesh::draw(RenderPass& pass) const {
    pass.bind_vertex_buffer(*vertex_buffer_);
    pass.bind_index_buffer(*index_buffer_);
    pass.draw_indexed(index_count_);
}

} // namespace slop
