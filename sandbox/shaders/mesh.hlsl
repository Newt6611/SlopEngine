#include "mesh_limits.h"

struct VertexInput {
    float3 position : TEXCOORD0;
    float3 color : TEXCOORD1;
};

struct VertexOutput {
    float4 position : SV_Position;
    float3 color : COLOR0;
};

cbuffer TransformUniform : register(b0, space1) {
    column_major float4x4 transforms[max_instances_per_draw];
};

VertexOutput vertex_main(VertexInput input, uint instance_id : SV_InstanceID) {
    VertexOutput output;
    output.position = mul(transforms[instance_id], float4(input.position, 1.0f));
    output.color = input.color;
    return output;
}

cbuffer MaterialUniform : register(b0, space3) {
    float4 base_color_factor;
};

float4 fragment_main(VertexOutput input) : SV_Target0 {
    return float4(input.color * base_color_factor.rgb, 1.0f);
}
