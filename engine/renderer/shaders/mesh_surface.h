struct VertexOutput {
    float4 Position : SV_Position;
    // Use distinct indices so separately compiled fragments can consume a subset.
    float3 Color : TEXCOORD0;
    float3 WorldNormal : TEXCOORD1;
    float3 WorldPosition : TEXCOORD2;
    float2 UV : TEXCOORD3;
    float4 WorldTangent : TEXCOORD4;
};

float3 SurfaceColor(VertexOutput input) {
    return input.Color * BaseColorFactor.rgb * BaseColorTexture.Sample(input.UV).rgb;
}

float3 SurfaceNormal(VertexOutput input, float3 normal) {
    if (NormalScale == 0.0f) {
        return normal;
    }

    float3 mapped = NormalTexture.Sample(input.UV).rgb * 2.0f - 1.0f;
    mapped.xy *= NormalScale;

    // Restore perpendicular axes after interpolation.
    float3 tangent = input.WorldTangent.xyz;
    tangent -= normal * dot(normal, tangent);
    if (dot(tangent, tangent) < 1e-12f || input.WorldTangent.w == 0.0f) {
        return normal;
    }
    tangent = normalize(tangent);
    float3 bitangent = cross(normal, tangent) * sign(input.WorldTangent.w);
    return normalize(tangent * mapped.x + bitangent * mapped.y + normal * mapped.z);
}
