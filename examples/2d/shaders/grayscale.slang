[[vk::binding(0, 2)]]
Sampler2D<float4> SceneTexture : register(t0, space2) : register(s0, space2);

[[vk::binding(0, 3)]]
cbuffer OutputUniform : register(b0, space3) {
    uint EncodeSRGB;
};

struct VertexOutput {
    float4 Position : SV_Position;
    float2 UV : TEXCOORD0;
};

[shader("vertex")]
VertexOutput VertexMain(uint vertex_id : SV_VertexID) {
    // The visible rectangle covers UV [0, 1] inside this oversized triangle.
    float2 uv = float2(vertex_id == 1 ? 2.0f : 0.0f, vertex_id == 2 ? 2.0f : 0.0f);
    VertexOutput output;
    output.Position = float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, 0.0f, 1.0f);
    output.UV = uv;
    return output;
}

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    // Sampling the sRGB target gives linear RGB for the luminance calculation.
    float4 color = SceneTexture.SampleLevel(input.UV, 0.0f);
    float gray = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));
    if (EncodeSRGB != 0) {
        gray = gray <= 0.0031308f ? 12.92f * gray : 1.055f * pow(gray, 1.0f / 2.4f) - 0.055f;
    }
    return float4(gray, gray, gray, color.a);
}
