#include "mesh_limits.h"

struct VertexInput {
    float3 position : TEXCOORD0;
    float3 color : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float3 normal : TEXCOORD3;
};

struct VertexOutput {
    float4 position : SV_Position;
    float3 color : COLOR0;
    float3 world_normal : TEXCOORD0;
};

cbuffer TransformUniform : register(b0, space1) {
    column_major float4x4 transforms[max_instances_per_draw];
};

cbuffer NormalUniform : register(b1, space1) {
    column_major float4x4 normal_matrices[max_instances_per_draw];
};

VertexOutput vertex_main(VertexInput input, uint instance_id : SV_InstanceID) {
    VertexOutput output;
    output.position = mul(transforms[instance_id], float4(input.position, 1.0f));
    output.color = input.color;
    output.world_normal = normalize(mul((float3x3)normal_matrices[instance_id], input.normal));
    return output;
}

cbuffer MaterialUniform : register(b0, space3) {
    float4 base_color_factor;
};

float4 fragment_main(VertexOutput input) : SV_Target0 {
    // World-space direction from the surface toward the light.
    float3 light_direction = normalize(float3(-0.4f, 0.8f, 0.5f));
    float3 normal = normalize(input.world_normal);
    float ambient = 0.2f;
    float diffuse = max(dot(normal, light_direction), 0.0f);
    float3 base_color = input.color * base_color_factor.rgb;
    return float4(base_color * (ambient + diffuse), 1.0f);
}
