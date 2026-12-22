#pragma once

#include "engine/rhi/texture.h"

#include <cstdint>
#include <optional>
#include <span>

namespace slop {

enum class VertexFormat { FLOAT2, FLOAT3 };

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
enum class FillMode { FILL, LINE };

struct DepthState {
    TextureFormat format;
    CompareOp compare_op = CompareOp::LESS;
    bool enable_test = true;
    bool enable_write = true;
};

struct GraphicsPipelineState {
    CullMode cull_mode = CullMode::NONE;
    FillMode fill_mode = FillMode::FILL;
    std::optional<DepthState> depth = std::nullopt;
};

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
