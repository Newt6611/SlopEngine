#pragma once

#include "engine/rhi/graphics_pipeline.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace slop {

struct Vertex {
    glm::vec3 Position;
    glm::vec3 Color;
    glm::vec2 UV;
    glm::vec3 Normal;
    glm::vec4 Tangent{0.0f}; // xyz direction, w handedness (0 if unavailable)

    [[nodiscard]] static VertexLayout GetLayout();
};

struct Primitive {
    std::uint32_t FirstIndex;
    std::uint32_t IndexCount;
    std::size_t MaterialIndex;
};

// Each mesh keeps local 16-bit indices. Offsets count elements in the model's buffers.
struct Mesh {
    std::uint32_t VertexOffset;
    std::uint32_t VertexCount;
    std::uint32_t IndexOffset;
    std::uint32_t IndexCount;
    std::vector<Primitive> Primitives;
};

} // namespace slop
