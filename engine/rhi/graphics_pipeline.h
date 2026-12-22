#pragma once

#include <cstdint>
#include <span>

namespace slop {

enum class VertexFormat { FLOAT2, FLOAT3 };

struct VertexAttribute {
    std::uint32_t location;
    VertexFormat format;
    std::uint32_t offset;
};

struct VertexLayout {
    std::uint32_t stride;
    std::span<const VertexAttribute> attributes;
};

class GraphicsPipeline {
public:
    virtual ~GraphicsPipeline() = 0;
};

inline GraphicsPipeline::~GraphicsPipeline() = default;

} // namespace slop
