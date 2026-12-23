#include "mesh_limits.h"

cbuffer LightCameraUniform : register(b0, space1) {
    column_major float4x4 LightViewProjection;
};

cbuffer ModelUniform : register(b1, space1) {
    column_major float4x4 ModelMatrices[max_instances_per_draw];
};

float4 VertexMain(float3 position : TEXCOORD0, uint instance_id : SV_InstanceID) : SV_Position {
    float4 world_position = mul(ModelMatrices[instance_id], float4(position, 1.0f));
    return mul(LightViewProjection, world_position);
}

// SDL requires a fragment shader even when the pipeline has no color targets.
void FragmentMain() {}
