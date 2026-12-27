[[vk::binding(0, 2)]]
Sampler2D<float4> SceneTexture : register(t0, space2) : register(s0, space2);

[[vk::binding(0, 3)]]
cbuffer BrightUniform : register(b0, space3) {
    float Threshold;
    uint EncodeSRGB;
};

float LinearToSRGB(float value) {
    return value <= 0.0031308f ? 12.92f * value : 1.055f * pow(value, 1.0f / 2.4f) - 0.055f;
}

[shader("fragment")]
float4 FragmentMain(float2 uv : TEXCOORD0) : SV_Target0 {
    float4 color = SceneTexture.SampleLevel(uv, 0.0f);
    float luminance = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));
    if (luminance <= Threshold) {
        return float4(0.0f, 0.0f, 0.0f, color.a);
    }
    if (EncodeSRGB != 0) {
        color.rgb = float3(LinearToSRGB(color.r), LinearToSRGB(color.g), LinearToSRGB(color.b));
    }
    return color;
}
