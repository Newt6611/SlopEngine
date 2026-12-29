[[vk::binding(0, 3)]]
cbuffer OutputUniform : register(b0, space3) {
    uint EncodeSRGB;
    float Aspect;
    float CornerRadius;
    float BorderWidth;
    float4 BorderColor;
};

float Coverage(float2 point, float2 extent, float radius) {
    float2 q = abs(point) - extent + radius;
    float distance = length(max(q, 0.0f)) + min(max(q.x, q.y), 0.0f) - radius;
    return saturate(0.5f - distance / max(fwidth(distance), 1e-6f));
}

float LinearToSRGB(float value) {
    return value <= 0.0031308f ? 12.92f * value : 1.055f * pow(value, 1.0f / 2.4f) - 0.055f;
}

[shader("fragment")]
float4 FragmentMain(float4 color : COLOR0, float2 uv : TEXCOORD0,
                    nointerpolation uint slot : TEXCOORD1) : SV_Target0 {
    float2 extent = float2(Aspect, 1.0f) * 0.5f;
    float2 point = (uv * 2.0f - 1.0f) * extent;
    float outer = Coverage(point, extent, CornerRadius);
    float inner = outer;
    if (BorderWidth > 0.0f) {
        inner = BorderWidth >= min(extent.x, extent.y) ? 0.0f :
            Coverage(point, extent - BorderWidth, max(CornerRadius - BorderWidth, 0.0f));
    }

    // Combine coverage before returning straight alpha, including transparent fills.
    float fill = inner * color.a;
    float rim = max(outer - inner, 0.0f) * BorderColor.a;
    float alpha = fill + rim;
    float3 rgb = (color.rgb * fill + BorderColor.rgb * rim) / max(alpha, 1e-6f);
    if (EncodeSRGB != 0) {
        rgb = saturate(rgb);
        rgb = float3(LinearToSRGB(rgb.r), LinearToSRGB(rgb.g), LinearToSRGB(rgb.b));
    }
    return float4(rgb, alpha);
}
