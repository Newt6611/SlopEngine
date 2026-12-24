[[vk::binding(0, 1)]]
cbuffer CameraUniform : register(b0, space1) {
    column_major float4x4 ViewProjection;
};

[[vk::binding(0, 2)]]
Sampler2D<float4> SpriteTexture : register(t0, space2) : register(s0, space2);

[[vk::binding(0, 3)]]
cbuffer OutputUniform : register(b0, space3) {
    uint EncodeSRGB;
};

struct VertexOutput {
    float4 Position : SV_Position;
    float4 Color : COLOR0;
    float2 UV : TEXCOORD0;
};

[shader("vertex")]
VertexOutput VertexMain(float2 position : TEXCOORD0, float4 color : TEXCOORD1, float2 uv : TEXCOORD2) {
    VertexOutput output;
    output.Position = mul(ViewProjection, float4(position, 0.0f, 1.0f));
    output.Color = color;
    output.UV = uv;
    return output;
}

float LinearToSRGB(float value) {
    if (value <= 0.0031308f) {
        return 12.92f * value;
    }
    return 1.055f * pow(value, 1.0f / 2.4f) - 0.055f;
}

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    float4 color = SpriteTexture.Sample(input.UV) * input.Color;
    if (EncodeSRGB != 0) {
        color.rgb = saturate(color.rgb);
        color.rgb = float3(LinearToSRGB(color.r), LinearToSRGB(color.g), LinearToSRGB(color.b));
    }
    return color;
}
