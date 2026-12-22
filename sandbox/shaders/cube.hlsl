struct VertexInput {
    float3 position : TEXCOORD0;
    float3 color : TEXCOORD1;
    float2 uv : TEXCOORD2;
};

struct VertexOutput {
    float4 position : SV_Position;
    float3 color : COLOR0;
    float2 uv : TEXCOORD0;
};

// SDL GPU reserves space1 for vertex uniform buffers.
cbuffer TransformUniform : register(b0, space1) {
    column_major float4x4 transform;
};

VertexOutput vertex_main(VertexInput input) {
    VertexOutput output;
    output.position = mul(transform, float4(input.position, 1.0f));
    output.color = input.color;
    output.uv = input.uv;
    return output;
}

// SDL Vulkan binds each texture and sampler as one descriptor.
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
Texture2D<float4> checker : register(t0, space2);
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
SamplerState checker_sampler : register(s0, space2);

float4 fragment_main(VertexOutput input) : SV_Target0 {
    return checker.Sample(checker_sampler, input.uv) * float4(input.color, 1.0f);
}
