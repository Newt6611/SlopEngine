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
    float3 world_position : TEXCOORD1;
};

cbuffer CameraUniform : register(b0, space1) {
    column_major float4x4 view_projection;
};

cbuffer ModelUniform : register(b1, space1) {
    column_major float4x4 model_matrices[max_instances_per_draw];
};

cbuffer NormalUniform : register(b2, space1) {
    column_major float4x4 normal_matrices[max_instances_per_draw];
};

VertexOutput vertex_main(VertexInput input, uint instance_id : SV_InstanceID) {
    VertexOutput output;
    float4 world_position = mul(model_matrices[instance_id], float4(input.position, 1.0f));
    output.position = mul(view_projection, world_position);
    output.world_position = world_position.xyz;
    output.color = input.color;
    output.world_normal = normalize(mul((float3x3)normal_matrices[instance_id], input.normal));
    return output;
}

cbuffer LightingUniform : register(b0, space3) {
    float4 camera_position;
    float4 light_direction;
};

cbuffer MaterialUniform : register(b1, space3) {
    float4 base_color_factor;
    float shininess;
};

float4 fragment_main(VertexOutput input) : SV_Target0 {
    float3 normal = normalize(input.world_normal);
    float3 view_direction = normalize(camera_position.xyz - input.world_position);
    float diffuse = max(dot(normal, light_direction.xyz), 0.0f);

    // The light vector points toward the source. reflect needs the incoming ray.
    float3 reflection = reflect(-light_direction.xyz, normal);
    float specular = 0.0f;
    if (diffuse > 0.0f) {
        specular = pow(saturate(dot(view_direction, reflection)), shininess);
    }

    float3 base_color = input.color * base_color_factor.rgb;
    float ambient = 0.2f;
    // Leave room for white highlights on the rings.
    float3 color = base_color * (ambient + 0.65f * diffuse) + 0.35f * specular;
    return float4(color, 1.0f);
}
