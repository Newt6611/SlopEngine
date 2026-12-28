[[vk::binding(0, 3)]]
cbuffer MaterialUniform : register(b0, space3) {
    float4 BaseColorFactor;
};

[shader("fragment")]
float4 FragmentMain(float3 color : TEXCOORD0, float3 worldNormal : TEXCOORD1) : SV_Target0 {
    float3 normalColor = normalize(worldNormal) * 0.5f + 0.5f;
    return float4(color * BaseColorFactor.rgb * normalColor, 1.0f);
}
