struct VertexInput {
    float3 position : TEXCOORD0;
    float3 color : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float3 normal : TEXCOORD3;
};

struct VertexOutput {
    float4 position : SV_Position;
    float3 color : COLOR0;
    float2 uv : TEXCOORD0;
    float3 world_normal : NORMAL0;
    nointerpolation uint show_normals : TEXCOORD1;
};

// SDL GPU reserves space1 for vertex uniform buffers.
cbuffer TransformUniform : register(b0, space1) {
    column_major float4x4 transform;
    column_major float4x4 normal_transform;
    uint show_normals;
};

VertexOutput vertex_main(VertexInput input) {
    VertexOutput output;
    output.position = mul(transform, float4(input.position, 1.0f));
    output.color = input.color;
    output.uv = input.uv;
    output.world_normal = normalize(mul((float3x3)normal_transform, input.normal));
    output.show_normals = show_normals;
    return output;
}

// SDL Vulkan binds each texture and sampler as one descriptor.
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
Texture2D<float4> base_texture : register(t0, space2);
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
SamplerState base_sampler : register(s0, space2);

#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
Texture2D<float4> detail_texture : register(t1, space2);
#ifdef __spirv__
[[vk::combinedImageSampler]]
#endif
SamplerState detail_sampler : register(s1, space2);

cbuffer MaterialUniform : register(b0, space3) {
    float4 base_color_factor;
};

float4 fragment_main(VertexOutput input) : SV_Target0 {
    if (input.show_normals != 0) {
        float3 normal = normalize(input.world_normal);
        return float4(normal * 0.5f + 0.5f, 1.0f);
    }

    float4 base = base_texture.Sample(base_sampler, input.uv);
    float4 detail = detail_texture.Sample(detail_sampler, input.uv);
    return float4(base.rgb * detail.rgb * input.color * base_color_factor.rgb, 1.0f);
}
