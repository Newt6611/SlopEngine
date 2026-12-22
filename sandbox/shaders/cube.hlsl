struct VertexInput {
    float3 position : TEXCOORD0;
    float3 color : TEXCOORD1;
};

struct VertexOutput {
    float4 position : SV_Position;
    float3 color : COLOR0;
};

// SDL GPU reserves space1 for vertex uniform buffers.
cbuffer TransformUniform : register(b0, space1) {
    column_major float4x4 transform;
};

VertexOutput vertex_main(VertexInput input) {
    VertexOutput output;
    output.position = mul(transform, float4(input.position, 1.0f));
    output.color = input.color;
    return output;
}

float4 fragment_main(VertexOutput input) : SV_Target0 {
    return float4(input.color, 1.0f);
}
