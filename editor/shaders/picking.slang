[[vk::binding(0, 2)]]
Sampler2D<float4> Image : register(t0, space2) : register(s0, space2);

[[vk::binding(0, 3)]]
cbuffer PickingUniform : register(b0, space3) {
    uint PickingID;
    float Aspect;
    float CornerRadius;
    float BorderWidth;
    float4 BorderColor;
};

bool InsideRect(float2 point, float2 extent, float radius) {
    float2 q = abs(point) - extent + radius;
    return length(max(q, 0.0f)) + min(max(q.x, q.y), 0.0f) <= radius;
}

// Reuse the sprite vertex shader. Each picking draw binds one image and one ID.
[shader("fragment")]
uint FragmentMain(float4 color : COLOR0, float2 uv : TEXCOORD0,
                  nointerpolation uint slot : TEXCOORD1) : SV_Target0 {
    // Transparent texels must preserve the ID of the sprite behind them.
    float alpha = Image.Sample(uv).a * color.a;
    // SpriteBatch encodes circles and rings above the texture slots.
    if (slot >= 16u) {
        float radius = length(uv * 2.0f - 1.0f);
        float inner = float(slot - 16u) / 65535.0f;
        if (radius > 1.0f || radius < inner)
            discard;
    } else if (Aspect > 0.0f) {
        float2 extent = float2(Aspect, 1.0f) * 0.5f;
        float2 point = (uv * 2.0f - 1.0f) * extent;
        if (!InsideRect(point, extent, CornerRadius))
            discard;
        if (BorderWidth > 0.0f && (BorderWidth >= min(extent.x, extent.y) ||
            !InsideRect(point, extent - BorderWidth, max(CornerRadius - BorderWidth, 0.0f))))
            alpha = BorderColor.a;
    }
    if (alpha <= 0.0f)
        discard;
    return PickingID;
}
