[[vk::binding(0, 2)]]
Sampler2D<float4> BaseColorTexture : register(t0, space2) : register(s0, space2);
#ifdef SLOP_WEBGPU
[[vk::binding(2, 2)]]
#else
[[vk::binding(1, 2)]]
#endif
Sampler2D<float4> NormalTexture : register(t1, space2) : register(s1, space2);

[[vk::binding(0, 3)]]
cbuffer MaterialUniform : register(b0, space3) {
    float4 BaseColorFactor;
    float Shininess;
    float NormalScale;
};

#include "mesh_surface.h"

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    float3 normal = SurfaceNormal(input, normalize(input.WorldNormal));
    return float4(SurfaceColor(input) * (normal * 0.5f + 0.5f), 1.0f);
}
