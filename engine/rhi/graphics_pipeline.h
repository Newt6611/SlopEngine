#pragma once

#include "engine/rhi/texture.h"

#include <cstdint>
#include <optional>
#include <span>

namespace slop {

enum class VertexFormat { FLOAT2, FLOAT3, FLOAT4 };

enum class CompareOp {
    NEVER,
    LESS,
    EQUAL,
    LESS_OR_EQUAL,
    GREATER,
    NOT_EQUAL,
    GREATER_OR_EQUAL,
    ALWAYS
};
enum class CullMode { NONE, FRONT, BACK };
enum class BlendMode { OPAQUE, STRAIGHT_ALPHA, ADDITIVE };
enum class FillMode { FILL, LINE };

struct DepthState {
    TextureFormat Format;
    slop::CompareOp CompareOp = slop::CompareOp::LESS;
    bool EnableTest = true;
    bool EnableWrite = true;
};

struct GraphicsPipelineState {
    slop::CullMode CullMode = slop::CullMode::NONE;
    slop::FillMode FillMode = slop::FillMode::FILL;
    slop::BlendMode BlendMode = slop::BlendMode::OPAQUE;
    // Offscreen pipelines depend on the format, not a particular texture or size.
    std::optional<TextureFormat> ColorFormat = std::nullopt;
    std::optional<DepthState> Depth = std::nullopt;
};

struct VertexAttribute {
    std::uint32_t Location;
    VertexFormat Format;
    std::uint32_t Offset;
};

// An empty layout lets the vertex shader generate positions from the vertex ID.
struct VertexLayout {
    std::uint32_t Stride = 0;
    std::span<const VertexAttribute> Attributes;
};

class GraphicsPipeline {
public:
    virtual ~GraphicsPipeline() = 0;
};

inline GraphicsPipeline::~GraphicsPipeline() = default;

} // namespace slop
