#include "mesh_limits.h"

struct VertexInput {
    float3 Position : TEXCOORD0;
    float3 Color : TEXCOORD1;
    float2 UV : TEXCOORD2;
    float3 Normal : TEXCOORD3;
};

struct VertexOutput {
    float4 Position : SV_Position;
    float3 Color : COLOR0;
    float3 WorldNormal : TEXCOORD0;
    float3 WorldPosition : TEXCOORD1;
};

cbuffer CameraUniform : register(b0, space1) {
    column_major float4x4 ViewProjection;
};

cbuffer ModelUniform : register(b1, space1) {
    column_major float4x4 ModelMatrices[max_instances_per_draw];
};

cbuffer NormalUniform : register(b2, space1) {
    column_major float4x4 NormalMatrices[max_instances_per_draw];
};

VertexOutput VertexMain(VertexInput input, uint instance_id : SV_InstanceID) {
    VertexOutput output;
    float4 world_position = mul(ModelMatrices[instance_id], float4(input.Position, 1.0f));
    output.Position = mul(ViewProjection, world_position);
    output.WorldPosition = world_position.xyz;
    output.Color = input.Color;
    output.WorldNormal = normalize(mul((float3x3)NormalMatrices[instance_id], input.Normal));
    return output;
}

cbuffer LightingUniform : register(b0, space3) {
    float4 CameraPosition;
    float4 LightDirection;
    float4 LightColorIntensity;
};

cbuffer MaterialUniform : register(b1, space3) {
    float4 BaseColorFactor;
    float Shininess;
};

float4 FragmentMain(VertexOutput input) : SV_Target0 {
    float3 normal = normalize(input.WorldNormal);
    float3 view_direction = normalize(CameraPosition.xyz - input.WorldPosition);
    float diffuse = max(dot(normal, LightDirection.xyz), 0.0f);

    // Opposite light and view directions have no unique halfway vector.
    float3 direction_sum = LightDirection.xyz + view_direction;
    float specular = 0.0f;
    if (diffuse > 0.0f && dot(direction_sum, direction_sum) > 1e-8f) {
        float3 halfway = normalize(direction_sum);
        specular = pow(saturate(dot(normal, halfway)), Shininess);
    }

    float3 base_color = input.Color * BaseColorFactor.rgb;
    float ambient = 0.2f;
    float3 sunlight = LightColorIntensity.rgb * LightColorIntensity.w;
    float3 direct = base_color * (0.65f * diffuse) + 0.35f * specular;
    float3 color = base_color * ambient + sunlight * direct;
    return float4(color, 1.0f);
}
