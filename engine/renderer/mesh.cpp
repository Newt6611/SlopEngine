#include "engine/renderer/mesh.h"

namespace slop {

static_assert(sizeof(Vertex) == 60 && offsetof(Vertex, UV) == 24 &&
              offsetof(Vertex, Normal) == 32 && offsetof(Vertex, Tangent) == 44);

VertexLayout Vertex::GetLayout() {
    // VertexLayout holds a span, so the attributes must outlive this call.
    static constexpr VertexAttribute attributes[] = {
        {0, VertexFormat::FLOAT3, offsetof(Vertex, Position)},
        {1, VertexFormat::FLOAT3, offsetof(Vertex, Color)},
        {2, VertexFormat::FLOAT2, offsetof(Vertex, UV)},
        {3, VertexFormat::FLOAT3, offsetof(Vertex, Normal)},
        {4, VertexFormat::FLOAT4, offsetof(Vertex, Tangent)},
    };
    return {sizeof(Vertex), attributes};
}

} // namespace slop
