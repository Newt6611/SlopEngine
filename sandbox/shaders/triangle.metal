#include <metal_stdlib>

struct VertexInput {
    metal::float2 position [[attribute(0)]];
    metal::float3 color [[attribute(1)]];
};

struct VertexOutput {
    metal::float4 position [[position]];
    metal::float3 color;
};

struct TransformUniform {
    metal::float4x4 transform;
};

vertex VertexOutput vertex_main(VertexInput input [[stage_in]],
                               constant TransformUniform& uniforms [[buffer(0)]]) {
    const metal::float4 position(input.position, 0.0f, 1.0f);
    return {uniforms.transform * position, input.color};
}

fragment metal::float4 fragment_main(VertexOutput input [[stage_in]]) {
    return metal::float4(input.color, 1.0f);
}
