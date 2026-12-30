[[vk::binding(0, 2)]]
Sampler2D<float4> Image : register(t0, space2) : register(s0, space2);

[[vk::binding(0, 3)]]
cbuffer PickingUniform : register(b0, space3) {
    uint PickingID;
};

// Reuse the sprite vertex shader. Each picking draw binds one image and one ID.
[shader("fragment")]
uint FragmentMain(float4 color : COLOR0, float2 uv : TEXCOORD0,
                  nointerpolation uint slot : TEXCOORD1) : SV_Target0 {
    // Transparent texels must preserve the ID of the sprite behind them.
    if (Image.Sample(uv).a * color.a <= 0.0f)
        discard;
    return PickingID;
}
