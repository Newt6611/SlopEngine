#include "engine/renderer/mesh.h"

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

} // namespace slop
