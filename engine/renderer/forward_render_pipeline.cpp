#include "engine/renderer/forward_render_pipeline.h"

#include "engine/assets/asset_manager.h"
#include "engine/camera/camera.h"
#include "engine/core/logger.h"
#include "engine/renderer/model.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/shaders/mesh_limits.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"

#include <glm/gtc/color_space.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace slop {
namespace {

constexpr auto depth_format = TextureFormat::DEPTH16_UNORM;

std::unique_ptr<GraphicsPipeline>
CreateMeshPipeline(RenderContext& context, const Swapchain* swapchain, CullMode cull_mode) {
    const bool depth_only = !swapchain;
    const char* name = depth_only ? "shadow" : "mesh";
    const auto& vertex_shader = context.Assets.LoadShader(name, ShaderStage::VERTEX,
                                                          {.UniformBuffers = depth_only ? 2u : 3u});
    const auto& fragment_shader = context.Assets.LoadShader(
        name, ShaderStage::FRAGMENT,
        depth_only ? ShaderResources{} : ShaderResources{.UniformBuffers = 2, .Samplers = 3});
    const GraphicsPipelineState state{
        .CullMode = cull_mode,
        .FillMode = FillMode::FILL,
        .Depth =
            DepthState{
                .Format = depth_format,
                .CompareOp = CompareOp::LESS,
                .EnableTest = true,
                .EnableWrite = true,
            },
    };
    auto layout = Vertex::GetLayout();
    if (depth_only) {
        // Keep the interleaved stride, fetching only the position at location zero.
        layout.Attributes = layout.Attributes.first(1);
    }
    return context.Device.CreateGraphicsPipeline(swapchain, vertex_shader, fragment_shader, layout,
                                                 state);
}

Camera CreateLightCamera(const DirectionalLight& sun) {
    const glm::vec3 center{0.0f};
    const float length = glm::length(sun.SurfaceToLight);
    if (!(length > 0.0f)) {
        log::Fatal("The light camera needs a nonzero sun direction");
    }
    const auto surface_to_sun = sun.SurfaceToLight / length;
    // Looking straight down requires an up vector other than world Y.
    const auto up = std::abs(surface_to_sun.y) > 0.999f ? glm::vec3{0, 0, 1} : glm::vec3{0, 1, 0};
    Camera camera;
    camera.SetPosition(center + surface_to_sun * 10.0f);
    camera.SetRotation(glm::quatLookAtRH(-surface_to_sun, up));
    camera.SetOrthographic(10.0f, 0.1f, 20.0f);
    camera.SetAspectRatio(1.0f);
    return camera;
}

struct PointLightUniform {
    glm::vec4 Position;
    glm::vec4 ColorIntensity;
};

struct SpotLightUniform {
    glm::vec4 Position;
    glm::vec4 ColorIntensity;
    glm::vec4 Forward;
    glm::vec4 CutoffCos;
};

struct LightingUniform {
    glm::vec4 CameraPosition;
    glm::vec4 SurfaceToSun;
    glm::vec4 SunColorIntensity;
    std::uint32_t PointLightCount;
    std::uint32_t SpotLightCount;
    std::uint32_t EncodeSRGB;
    std::uint32_t Padding;
    std::array<PointLightUniform, max_point_lights> PointLights;
    std::array<SpotLightUniform, max_spot_lights> SpotLights;
    glm::mat4 LightViewProjection;
};

struct MaterialUniform {
    glm::vec4 BaseColorFactor;
    float Shininess;
    float NormalScale;
    float Padding[2]{};
};

static_assert(sizeof(PointLightUniform) == 32 && sizeof(SpotLightUniform) == 64);
static_assert(offsetof(LightingUniform, PointLights) == 64);
static_assert(offsetof(LightingUniform, SpotLights) == 64 + 32 * max_point_lights);
static_assert(offsetof(LightingUniform, LightViewProjection) ==
              64 + 32 * max_point_lights + 64 * max_spot_lights);
static_assert(sizeof(MaterialUniform) == 32 && offsetof(MaterialUniform, NormalScale) == 20);

void PushFrameUniforms(CommandBuffer& commands, const Camera& camera,
                       const glm::mat4& light_view_projection, const RenderScene& scene,
                       bool encode_srgb) {
    const auto& point_lights = scene.PointLights;
    const auto& spot_lights = scene.SpotLights;
    if (point_lights.size() > max_point_lights || spot_lights.size() > max_spot_lights) {
        log::Fatal("Lighting uniform supports at most {} point lights and {} spot lights",
                   max_point_lights, max_spot_lights);
    }

    const auto view_projection = camera.GetViewProjectionMatrix();
    LightingUniform lighting{};
    lighting.CameraPosition = glm::vec4(camera.GetPosition(), 1.0f);
    if (const auto& sun = scene.Sun) {
        lighting.SurfaceToSun = glm::vec4(glm::normalize(sun->SurfaceToLight), 0.0f);
        lighting.SunColorIntensity = glm::vec4(sun->Color, std::max(sun->Intensity, 0.0f));
    }
    lighting.LightViewProjection = light_view_projection;
    lighting.EncodeSRGB = encode_srgb;
    lighting.PointLightCount = static_cast<std::uint32_t>(point_lights.size());
    lighting.SpotLightCount = static_cast<std::uint32_t>(spot_lights.size());

    for (std::size_t i = 0; i < point_lights.size(); ++i) {
        const auto& light = point_lights[i];
        lighting.PointLights[i] = {
            .Position = glm::vec4(light.Position, 1.0f),
            .ColorIntensity = glm::vec4(light.Color, std::max(light.Intensity, 0.0f)),
        };
    }

    for (std::size_t i = 0; i < spot_lights.size(); ++i) {
        const auto& light = spot_lights[i];
        const float outer = std::clamp(light.OuterCutoffDegrees, 0.0f, 90.0f);
        const float inner = std::clamp(light.InnerCutoffDegrees, 0.0f, outer);
        lighting.SpotLights[i] = {
            .Position = glm::vec4(light.Position, 1.0f),
            .ColorIntensity = glm::vec4(light.Color, std::max(light.Intensity, 0.0f)),
            .Forward = glm::vec4(light.Forward, 0.0f),
            .CutoffCos =
                glm::vec4(glm::cos(glm::radians(inner)), glm::cos(glm::radians(outer)), 0.0f, 0.0f),
        };
    }

    commands.PushVertexUniformData(0, std::as_bytes(std::span{&view_projection, 1}));
    commands.PushFragmentUniformData(0, std::as_bytes(std::span{&lighting, 1}));
}

void DrawModel(CommandBuffer& commands, RenderPass& pass, const Model& model,
               const glm::mat4& model_transform, const TextureBinding* fallback) {
    const bool depth_only = fallback == nullptr;
    model.Bind(pass);
    auto instances = model.GetInstances();
    std::array<glm::mat4, max_instances_per_draw> model_matrices;
    // Use float4x4 for both arrays so C++ and Slang agree on column padding.
    std::array<glm::mat4, max_instances_per_draw> normal_matrices;
    while (!instances.empty()) {
        const auto mesh_index = instances.front().MeshIndex;
        std::uint32_t count = 0;
        while (count < instances.size() && count < model_matrices.size() &&
               instances[count].MeshIndex == mesh_index) {
            const auto model_to_world = model_transform * instances[count].Transform;
            model_matrices[count] = model_to_world;
            if (!depth_only) {
                normal_matrices[count] =
                    glm::mat4(glm::inverseTranspose(glm::mat3(model_to_world)));
            }
            ++count;
        }
        // Each draw starts at instance 0, including the next batch of a large mesh group.
        commands.PushVertexUniformData(1, std::as_bytes(std::span(model_matrices).first(count)));
        instances = instances.subspan(count);
        const auto& mesh = model.GetMesh(mesh_index);
        if (depth_only) {
            // All opaque primitives share the same depth-only state.
            pass.DrawIndexed(mesh.IndexCount, mesh.IndexOffset, mesh.VertexOffset, count);
            continue;
        }

        commands.PushVertexUniformData(2, std::as_bytes(std::span(normal_matrices).first(count)));
        for (const auto& primitive : mesh.Primitives) {
            const auto& material = model.GetMaterial(primitive.MaterialIndex);
            const auto& texture = material.BaseColorImage
                                      ? model.GetTexture(*material.BaseColorImage)
                                      : fallback->Texture;
            const TextureBinding binding{texture, fallback->Sampler};
            pass.BindFragmentSamplers(0, std::span{&binding, 1});
            // Slot 2 must be bound even when NormalScale disables normal mapping.
            const auto& normal_texture =
                material.NormalImage ? model.GetTexture(*material.NormalImage) : fallback->Texture;
            const TextureBinding normal_binding{normal_texture, fallback->Sampler};
            pass.BindFragmentSamplers(2, std::span{&normal_binding, 1});
            const MaterialUniform surface{
                .BaseColorFactor = material.BaseColorFactor,
                .Shininess = 32.0f,
                .NormalScale = material.NormalImage ? material.NormalScale : 0.0f,
            };
            commands.PushFragmentUniformData(1, std::as_bytes(std::span{&surface, 1}));
            pass.DrawIndexed(primitive.IndexCount, mesh.IndexOffset + primitive.FirstIndex,
                             mesh.VertexOffset, count);
        }
    }
}

} // namespace

ForwardRenderPipeline::ForwardRenderPipeline() = default;
ForwardRenderPipeline::~ForwardRenderPipeline() = default;

void ForwardRenderPipeline::CreateResources(RenderContext& context) {
    white_texture_ = context.Device.CreateTexture({
        .Width = 1,
        .Height = 1,
        .Format = TextureFormat::RGBA8_SRGB,
        .Usage = TextureUsageFlags::SAMPLED,
    });
    sampler_ = context.Device.CreateSampler({
        .Filter = Filter::LINEAR,
        .AddressMode = AddressMode::REPEAT,
    });
    shadow_map_ = context.Device.CreateTexture({
        .Width = 1024,
        .Height = 1024,
        .Format = depth_format,
        .Usage = TextureUsageFlags::DEPTH_STENCIL_TARGET | TextureUsageFlags::SAMPLED,
    });
    shadow_sampler_ = context.Device.CreateSampler({
        .Filter = Filter::NEAREST,
        .AddressMode = AddressMode::CLAMP_TO_EDGE,
    });
    const bool encode_in_shader = !context.Swapchain.EncodesSRGB();
    log::Info("sRGB output encoding: {}", encode_in_shader ? "fragment shader" : "swapchain");
    // Clears bypass the fragment shader. Keep the same displayed background on both paths.
    const glm::vec3 background_srgb{0.2f, 0.3f, 0.4f};
    const auto clear =
        encode_in_shader ? background_srgb : glm::convertSRGBToLinear(background_srgb);
    background_.ClearColor = {clear.r, clear.g, clear.b, 1.0f};

    constexpr std::array<std::uint8_t, 4> white_pixel{255, 255, 255, 255};
    UploadBatch upload;
    upload.Add(std::as_bytes(std::span{white_pixel}), *white_texture_);
    auto pass = context.Commands.BeginCopyPass();
    upload.Record(context.Device, *pass);
}

void ForwardRenderPipeline::PreparePipelines(RenderContext& context, const RenderScene& scene) {
    // Both passes must agree on winding, including mirrored entity transforms.
    const bool mirrored = std::ranges::any_of(scene.Items, [](const RenderItem& item) {
        return glm::determinant(glm::mat3(item.ModelToWorld)) < 0.0f ||
               std::ranges::any_of(item.Model.GetInstances(), &MeshInstance::Mirrored);
    });
    const auto required_cull = mirrored ? CullMode::NONE : CullMode::BACK;
    if (pipeline_ && cull_mode_ == required_cull) {
        return;
    }
    auto main = CreateMeshPipeline(context, &context.Swapchain, required_cull);
    auto shadow = CreateMeshPipeline(context, nullptr, required_cull);
    if (!main || !shadow) {
        log::Fatal("Cannot create the renderer pipelines");
    }
    pipeline_ = std::move(main);
    shadow_pipeline_ = std::move(shadow);
    cull_mode_ = required_cull;
}

void ForwardRenderPipeline::RenderShadows(CommandBuffer& commands, const RenderScene& scene,
                                          const glm::mat4& light_view_projection) {
    const DepthAttachment depth{.Texture = *shadow_map_, .StoreOp = StoreOp::STORE};
    auto pass = commands.BeginRenderPass(std::nullopt, depth);
    if (!scene.Sun) {
        return; // Keep the sampled depth map clear when there is no sun.
    }
    pass->BindGraphicsPipeline(*shadow_pipeline_);
    commands.PushVertexUniformData(0, std::as_bytes(std::span{&light_view_projection, 1}));
    for (const auto& item : scene.Items) {
        DrawModel(commands, *pass, item.Model, item.ModelToWorld, nullptr);
    }
}

void ForwardRenderPipeline::RenderMainPass(RenderContext& context, const RenderScene& scene,
                                           Camera camera, const glm::mat4& light_view_projection) {
    auto& commands = context.Commands;
    auto pass = commands.BeginRenderPass(background_, DepthAttachment{.Texture = *depth_texture_});
    pass->BindGraphicsPipeline(*pipeline_);
    const TextureBinding shadow_binding{*shadow_map_, *shadow_sampler_};
    pass->BindFragmentSamplers(1, std::span{&shadow_binding, 1});
    camera.SetAspectRatio(pass->GetAspectRatio());
    PushFrameUniforms(commands, camera, light_view_projection, scene,
                      !context.Swapchain.EncodesSRGB());
    const TextureBinding fallback{*white_texture_, *sampler_};
    for (const auto& item : scene.Items) {
        DrawModel(commands, *pass, item.Model, item.ModelToWorld, &fallback);
    }
}

void ForwardRenderPipeline::Render(RenderContext& context, const RenderScene& scene,
                                   const Camera& camera) {
    if (!white_texture_) {
        CreateResources(context);
    }
    PreparePipelines(context, scene);
    const auto size = context.Size;
    if (!depth_texture_ || depth_texture_->GetWidth() != size.Width ||
        depth_texture_->GetHeight() != size.Height) {
        depth_texture_ = context.Device.CreateTexture({
            .Width = size.Width,
            .Height = size.Height,
            .Format = depth_format,
            .Usage = TextureUsageFlags::DEPTH_STENCIL_TARGET,
        });
    }

    // Both passes use the square shadow projection, even in the window-sized preview.
    const auto& sun = scene.Sun;
    const auto light_camera = sun ? CreateLightCamera(*sun) : camera;
    const auto light_view_projection = light_camera.GetViewProjectionMatrix();
    RenderShadows(context.Commands, scene, light_view_projection);
    RenderMainPass(context, scene, context.PreviewLight ? light_camera : camera,
                   light_view_projection);
}

} // namespace slop
