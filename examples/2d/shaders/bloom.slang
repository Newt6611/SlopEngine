[[vk::binding(0, 2)]]
Sampler2D<float4> SceneTexture : register(t0, space2) : register(s0, space2);
#ifdef SLOP_WEBGPU
[[vk::binding(2, 2)]]
#else
[[vk::binding(1, 2)]]
#endif
Sampler2D<float4> BlurredHighlights : register(t1, space2) : register(s1, space2);

[[vk::binding(0, 3)]]
cbuffer BloomUniform : register(b0, space3) {
    float Strength;
    uint EncodeSRGB;
    uint ToneMap;
    float Exposure;
};

float LinearToSRGB(float value) {
    return value <= 0.0031308f ? 12.92f * value : 1.055f * pow(value, 1.0f / 2.4f) - 0.055f;
}

[shader("fragment")]
float4 FragmentMain(float2 uv : TEXCOORD0) : SV_Target0 {
    float4 scene = SceneTexture.SampleLevel(uv, 0.0f);
    float3 glow = BlurredHighlights.SampleLevel(uv, 0.0f).rgb;
    // Expose both the scene and its glow before compressing the highlights.
    float3 color = (scene.rgb + Strength * glow) * Exposure;
    // Reinhard compresses HDR values into [0, 1) before sRGB encoding.
    if (ToneMap != 0) {
        color = color / (1.0f + color);
    }
    if (EncodeSRGB != 0) {
        color = float3(LinearToSRGB(color.r), LinearToSRGB(color.g), LinearToSRGB(color.b));
    }
    return float4(color, scene.a);
}
