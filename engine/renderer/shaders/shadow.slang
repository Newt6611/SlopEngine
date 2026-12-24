#include "mesh_limits.h"

[[vk::binding(0, 1)]]
cbuffer LightCameraUniform : register(b0, space1) {
    column_major float4x4 LightViewProjection;
};

[[vk::binding(1, 1)]]
cbuffer ModelUniform : register(b1, space1) {
    column_major float4x4 ModelMatrices[max_instances_per_draw];
};

[shader("vertex")]
float4 VertexMain(float3 position : TEXCOORD0, uint instance_id : SV_InstanceID) : SV_Position {
    float4 world_position = mul(ModelMatrices[instance_id], float4(position, 1.0f));
    return mul(LightViewProjection, world_position);
}

// SDL requires a fragment shader even when the pipeline has no color targets.
[shader("fragment")]
void FragmentMain() {}
