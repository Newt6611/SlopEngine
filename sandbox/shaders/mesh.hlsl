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
    float4 SurfaceToSun;
    float4 SunColorIntensity;
    float4 PointPosition;
    float4 PointColorIntensity;
    float4 SpotPosition;
    float4 SpotForward;
    float4 SpotColorIntensity;
    float4 SpotCutoffCos;
};

cbuffer MaterialUniform : register(b1, space3) {
    float4 BaseColorFactor;
    float Shininess;
};

float3 BlinnPhong(float3 base_color, float3 normal, float3 surface_to_camera, float3 surface_to_light) {
    float diffuse = max(dot(normal, surface_to_light), 0.0f);

    // Opposite light and view directions have no unique halfway vector.
    float3 direction_sum = surface_to_light + surface_to_camera;
    float specular = 0.0f;
    if (diffuse > 0.0f && dot(direction_sum, direction_sum) > 1e-8f) {
        float3 halfway = normalize(direction_sum);
        specular = pow(saturate(dot(normal, halfway)), Shininess);
    }

    return base_color * (0.65f * diffuse) + 0.35f * specular;
}

float SpotCone(float3 light_to_surface) {
    float cos_theta = dot(SpotForward.xyz, light_to_surface);
    float inner_cos = SpotCutoffCos.x;
    float outer_cos = SpotCutoffCos.y;
    // Equal cutoffs give a hard edge.
    if (inner_cos <= outer_cos) {
        return cos_theta >= outer_cos ? 1.0f : 0.0f;
    }
    return saturate((cos_theta - outer_cos) / (inner_cos - outer_cos));
}

float3 LocalLight(float3 light_offset, float4 color_intensity, bool is_spot,
                  float3 base_color, float3 normal, float3 surface_to_camera) {
    float distance_squared = dot(light_offset, light_offset);
    if (distance_squared <= 0.0f) {
        return 0.0f;
    }

    float3 surface_to_light = light_offset * rsqrt(distance_squared);
    float3 light_to_surface = -surface_to_light;
    float cone = is_spot ? SpotCone(light_to_surface) : 1.0f;
    // Cap the falloff inside 0.1 world units without changing the unit direction.
    float attenuation = 1.0f / max(distance_squared, 0.01f);
    float3 radiance = color_intensity.rgb * color_intensity.w * attenuation * cone;
    return radiance * BlinnPhong(base_color, normal, surface_to_camera, surface_to_light);
}

float4 FragmentMain(VertexOutput input) : SV_Target0 {
    float3 normal = normalize(input.WorldNormal);
    float3 surface_to_camera = normalize(CameraPosition.xyz - input.WorldPosition);
    float3 base_color = input.Color * BaseColorFactor.rgb;
    float3 ambient = base_color * 0.2f;

    float3 sunlight = SunColorIntensity.rgb * SunColorIntensity.w;
    float3 directional = sunlight * BlinnPhong(base_color, normal, surface_to_camera, SurfaceToSun.xyz);

    float3 point_light = LocalLight(PointPosition.xyz - input.WorldPosition, PointColorIntensity,
                                    false, base_color, normal, surface_to_camera);
    float3 spot_light = LocalLight(SpotPosition.xyz - input.WorldPosition, SpotColorIntensity,
                                   true, base_color, normal, surface_to_camera);

    return float4(ambient + directional + point_light + spot_light, 1.0f);
}
