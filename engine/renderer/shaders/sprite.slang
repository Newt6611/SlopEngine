[[vk::binding(0, 1)]]
cbuffer CameraUniform : register(b0, space1) {
    column_major float4x4 ViewProjection;
};

#ifdef SLOP_WEBGPU
static const int sampler_stride = 2;
#else
static const int sampler_stride = 1;
#endif

// Generate separate texture bindings and switch cases from one list.
#define FOR_EACH_SLOT(X) \
    X(0) X(1) X(2) X(3) \
    X(4) X(5) X(6) X(7) \
    X(8) X(9) X(10) X(11) \
    X(12) X(13) X(14) X(15)

#define DECLARE_TEXTURE(i) \
    [[vk::binding(i * sampler_stride, 2)]] \
    Sampler2D<float4> SpriteTexture##i : register(t##i, space2) : register(s##i, space2);

FOR_EACH_SLOT(DECLARE_TEXTURE)
#undef DECLARE_TEXTURE

[[vk::binding(0, 3)]]
cbuffer OutputUniform : register(b0, space3) {
    uint EncodeSRGB;
};

struct VertexOutput {
    float4 Position : SV_Position;
    float4 Color : COLOR0;
    float2 UV : TEXCOORD0;
    nointerpolation uint Slot : TEXCOORD1;
};

[shader("vertex")]
VertexOutput VertexMain(float2 position : TEXCOORD0, float4 color : TEXCOORD1, float3 uv_and_slot : TEXCOORD2) {
    VertexOutput output;
    output.Position = mul(ViewProjection, float4(position, 0.0f, 1.0f));
    output.Color = color;
    output.UV = uv_and_slot.xy;
    output.Slot = uint(uv_and_slot.z);
    return output;
}

float LinearToSRGB(float value) {
    if (value <= 0.0031308f) {
        return 12.92f * value;
    }
    return 1.055f * pow(value, 1.0f / 2.4f) - 0.055f;
}

// Compute gradients before neighboring pixels branch to different texture slots.
float4 SampleSprite(uint slot, float2 uv) {
    float2 dx = ddx(uv), dy = ddy(uv);
    // SpriteBatch reserves values above the texture table for analytic circles.
    if (slot >= 16u) {
        float inner = float(slot - 16u) / 65535.0f;
        float2 p = uv * 2.0f - 1.0f;
        float radius = length(p);
        float2 normal = p / max(radius, 1e-6f);
        // Project the pixel footprint onto the radial direction for a one-pixel edge.
        float width = max(2.0f * length(float2(dot(normal, dx), dot(normal, dy))), 1e-6f);
        float alpha = saturate(0.5f + (1.0f - radius) / width);
        if (inner > 0.0f)
            alpha -= saturate(0.5f + (inner - radius) / width);
        return float4(1.0f, 1.0f, 1.0f, alpha);
    }
    switch (slot) {
#define SAMPLE_TEXTURE(i) case i: return SpriteTexture##i.SampleGrad(uv, dx, dy);
        FOR_EACH_SLOT(SAMPLE_TEXTURE)
#undef SAMPLE_TEXTURE
    }
    return float4(1.0f, 0.0f, 1.0f, 1.0f);
}
#undef FOR_EACH_SLOT

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    float4 color = SampleSprite(input.Slot, input.UV) * input.Color;
    if (EncodeSRGB != 0) {
        color.rgb = saturate(color.rgb);
        color.rgb = float3(LinearToSRGB(color.r), LinearToSRGB(color.g), LinearToSRGB(color.b));
    }
    return color;
}
