#include "mesh_limits.h"

struct VertexInput {
    float3 Position : TEXCOORD0;
    float3 Color : TEXCOORD1;
    float2 UV : TEXCOORD2;
    float3 Normal : TEXCOORD3;
    float4 Tangent : TEXCOORD4;
};

struct VertexOutput {
    float4 Position : SV_Position;
    // Use distinct indices so separately compiled fragments can consume a subset.
    float3 Color : TEXCOORD0;
    float3 WorldNormal : TEXCOORD1;
    float3 WorldPosition : TEXCOORD2;
    float2 UV : TEXCOORD3;
    float4 WorldTangent : TEXCOORD4;
};

[[vk::binding(0, 1)]]
cbuffer CameraUniform : register(b0, space1) {
    column_major float4x4 ViewProjection;
};

[[vk::binding(1, 1)]]
cbuffer ModelUniform : register(b1, space1) {
    column_major float4x4 ModelMatrices[max_instances_per_draw];
};

[[vk::binding(2, 1)]]
cbuffer NormalUniform : register(b2, space1) {
    column_major float4x4 NormalMatrices[max_instances_per_draw];
};

[shader("vertex")]
VertexOutput VertexMain(VertexInput input, uint instance_id : SV_InstanceID) {
    VertexOutput output;
    float4 world_position = mul(ModelMatrices[instance_id], float4(input.Position, 1.0f));
    output.Position = mul(ViewProjection, world_position);
    output.WorldPosition = world_position.xyz;
    output.Color = input.Color;
    output.UV = input.UV;
    output.WorldNormal = normalize(mul((float3x3)NormalMatrices[instance_id], input.Normal));
    // A mirrored instance reverses the tangent frame's handedness.
    float3x3 linear_model = (float3x3)ModelMatrices[instance_id];
    float3 tangent = mul(linear_model, input.Tangent.xyz);
    output.WorldTangent = float4(tangent, input.Tangent.w * sign(determinant(linear_model)));
    return output;
}

struct PointLightUniform {
    float4 Position;
    float4 ColorIntensity;
};

struct SpotLightUniform {
    float4 Position;
    float4 ColorIntensity;
    float4 Forward;
    float4 CutoffCos;
};

[[vk::binding(0, 3)]]
cbuffer LightingUniform : register(b0, space3) {
    float4 CameraPosition;
    float4 SurfaceToSun;
    float4 SunColorIntensity;
    uint PointLightCount;
    uint SpotLightCount;
    uint EncodeSRGB;
    uint Padding;
    PointLightUniform PointLights[max_point_lights];
    SpotLightUniform SpotLights[max_spot_lights];
    column_major float4x4 LightViewProjection;
};

// Vulkan combines each texture/sampler pair. WGSL assigns two consecutive bindings.
#ifdef SLOP_WEBGPU
static const int sampler_stride = 2;
#else
static const int sampler_stride = 1;
#endif

[[vk::binding(0, 2)]]
Sampler2D<float4> BaseColorTexture : register(t0, space2) : register(s0, space2);
[[vk::binding(sampler_stride, 2)]]
Sampler2D<float> ShadowMap : register(t1, space2) : register(s1, space2);
[[vk::binding(2 * sampler_stride, 2)]]
Sampler2D<float4> NormalTexture : register(t2, space2) : register(s2, space2);

[[vk::binding(1, 3)]]
cbuffer MaterialUniform : register(b1, space3) {
    float4 BaseColorFactor;
    float Shininess;
    float NormalScale;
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

float SpotCone(SpotLightUniform light, float3 light_to_surface) {
    float cos_theta = dot(light.Forward.xyz, light_to_surface);
    float inner_cos = light.CutoffCos.x;
    float outer_cos = light.CutoffCos.y;
    // Equal cutoffs give a hard edge.
    if (inner_cos <= outer_cos) {
        return cos_theta >= outer_cos ? 1.0f : 0.0f;
    }
    return saturate((cos_theta - outer_cos) / (inner_cos - outer_cos));
}

float3 LocalLight(float3 light_offset, float4 color_intensity, float3 base_color,
                  float3 normal, float3 surface_to_camera, int spot_index = -1) {
    float distance_squared = dot(light_offset, light_offset);
    if (distance_squared <= 0.0f) {
        return 0.0f;
    }

    float3 surface_to_light = light_offset * rsqrt(distance_squared);
    float3 light_to_surface = -surface_to_light;
    float cone = 1.0f;
    if (spot_index >= 0) {
        cone = SpotCone(SpotLights[spot_index], light_to_surface);
    }
    // Cap the falloff inside 0.1 world units without changing the unit direction.
    float attenuation = 1.0f / max(distance_squared, 0.01f);
    float3 radiance = color_intensity.rgb * color_intensity.w * attenuation * cone;
    return radiance * BlinnPhong(base_color, normal, surface_to_camera, surface_to_light);
}

float SunVisibility(float3 world_position, float3 normal) {
    float4 light_clip = mul(LightViewProjection, float4(world_position, 1.0f));
    float3 light_ndc = light_clip.xyz / light_clip.w;

    // UV starts at the top left. Depth is already in [0, 1] inside the light frustum.
    float2 uv = light_ndc.xy * float2(0.5f, -0.5f) + 0.5f;
    float current_depth = light_ndc.z;
    if (any(uv < 0.0f) || any(uv > 1.0f) || current_depth < 0.0f || current_depth > 1.0f) {
        return 1.0f;
    }

    // At grazing angles, depth varies more across a single shadow texel.
    float facing = saturate(dot(normal, SurfaceToSun.xyz));
    float bias = max(0.005f * (1.0f - facing), 0.0005f);

    uint width, height;
    // Query the texture alone so Slang does not emit the sampler as a dimension argument.
    ShadowMap.__getTexture().GetDimensions(width, height);
    float2 texel_size = 1.0f / float2(width, height);

    // PCF averages visibility after each depth comparison.
    float visibility = 0.0f;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            float2 sample_uv = uv + float2(x, y) * texel_size;
            float closest_depth = ShadowMap.SampleLevel(sample_uv, 0.0f);
            visibility += current_depth > closest_depth + bias ? 0.0f : 1.0f;
        }
    }
    return visibility / 9.0f;
}

float LinearToSRGB(float value) {
    if (value <= 0.0031308f) {
        return 12.92f * value;
    }
    return 1.055f * pow(value, 1.0f / 2.4f) - 0.055f;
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

[shader("fragment")]
float4 FragmentMain(VertexOutput input) : SV_Target0 {
    float3 geometric_normal = normalize(input.WorldNormal);
    float3 normal = SurfaceNormal(input, geometric_normal);
    float3 surface_to_camera = normalize(CameraPosition.xyz - input.WorldPosition);
    float3 texel = BaseColorTexture.Sample(input.UV).rgb;
    float3 base_color = input.Color * BaseColorFactor.rgb * texel;
    float3 ambient = base_color * 0.2f;

    float3 sunlight = SunColorIntensity.rgb * SunColorIntensity.w;
    float3 directional = sunlight * BlinnPhong(base_color, normal, surface_to_camera, SurfaceToSun.xyz);

    float3 color = ambient + directional * SunVisibility(input.WorldPosition, geometric_normal);
    for (uint i = 0; i < PointLightCount; ++i) {
        PointLightUniform light = PointLights[i];
        color += LocalLight(light.Position.xyz - input.WorldPosition, light.ColorIntensity,
                            base_color, normal, surface_to_camera);
    }
    for (uint i = 0; i < SpotLightCount; ++i) {
        SpotLightUniform light = SpotLights[i];
        color += LocalLight(light.Position.xyz - input.WorldPosition, light.ColorIntensity,
                            base_color, normal, surface_to_camera, int(i));
    }
    // Apply the transfer function once, after all lighting has been accumulated.
    if (EncodeSRGB != 0) {
        color = saturate(color);
        color = float3(LinearToSRGB(color.r), LinearToSRGB(color.g), LinearToSRGB(color.b));
    }
    return float4(color, 1.0f);
}
