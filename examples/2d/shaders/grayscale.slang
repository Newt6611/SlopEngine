[[vk::binding(0, 2)]]
Sampler2D<float4> SceneTexture : register(t0, space2) : register(s0, space2);

[[vk::binding(0, 3)]]
cbuffer OutputUniform : register(b0, space3) {
    uint EncodeSRGB;
};

[shader("fragment")]
float4 FragmentMain(float2 uv : TEXCOORD0) : SV_Target0 {
    // Sampling the sRGB target gives linear RGB for the luminance calculation.
    float4 color = SceneTexture.SampleLevel(uv, 0.0f);
    float gray = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));
    if (EncodeSRGB != 0) {
        gray = gray <= 0.0031308f ? 12.92f * gray : 1.055f * pow(gray, 1.0f / 2.4f) - 0.055f;
    }
    return float4(gray, gray, gray, color.a);
}
