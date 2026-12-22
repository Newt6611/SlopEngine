#pragma once

#include "engine/rhi/graphics_pipeline.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace slop {

struct Vertex {
    glm::vec3 position;
    glm::vec3 color;
    glm::vec2 uv;
    glm::vec3 normal;

    [[nodiscard]] static VertexLayout get_layout();
};

struct Primitive {
    std::uint32_t first_index;
    std::uint32_t index_count;
    std::size_t material_index;
};

// Each mesh keeps local 16-bit indices. Offsets count elements in the model's buffers.
struct Mesh {
    std::uint32_t vertex_offset;
    std::uint32_t vertex_count;
    std::uint32_t index_offset;
    std::uint32_t index_count;
    std::vector<Primitive> primitives;
};

} // namespace slop
