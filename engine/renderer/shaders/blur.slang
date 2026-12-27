[[vk::binding(0, 2)]]
Sampler2D<float4> Source : register(t0, space2) : register(s0, space2);

[[vk::binding(0, 3)]]
cbuffer BlurUniform : register(b0, space3) {
    float2 TexelStep;
    uint EncodeSRGB;
};

float LinearToSRGB(float value) {
    return value <= 0.0031308f ? 12.92f * value : 1.055f * pow(value, 1.0f / 2.4f) - 0.055f;
}

[shader("fragment")]
float4 FragmentMain(float2 uv : TEXCOORD0) : SV_Target0 {
    // Normalized Gaussian weights for sigma = 2 texels, mirrored around the center.
    static const float weights[5] = {0.204164f, 0.180174f, 0.123832f, 0.066282f, 0.027631f};
    float4 color = Source.SampleLevel(uv, 0.0f) * weights[0];
    for (int i = 1; i <= 4; ++i) {
        float2 offset = TexelStep * i;
        color += Source.SampleLevel(uv - offset, 0.0f) * weights[i];
        color += Source.SampleLevel(uv + offset, 0.0f) * weights[i];
    }
    if (EncodeSRGB != 0) {
        color.rgb = float3(LinearToSRGB(color.r), LinearToSRGB(color.g), LinearToSRGB(color.b));
    }
    return color;
}
