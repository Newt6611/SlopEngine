#include "engine/camera/camera.h"
#include "engine/core/logger.h"
#include "engine/core/timer.h"
#include "engine/input/sdl_input.h"
#include "engine/renderer/gltf.h"
#include "engine/renderer/light.h"
#include "engine/renderer/model.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"
#include "sandbox/camera_controller.h"
#include "sandbox/shaders/mesh_limits.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_main.h>

#include <glm/gtc/color_space.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace {

constexpr auto depth_format = slop::TextureFormat::DEPTH16_UNORM;

std::string AssetPath(const std::string& relative_path) {
    const char* base_path = SDL_GetBasePath();
    if (!base_path) {
        slop::log::Fatal("Cannot locate sandbox: {}", SDL_GetError());
    }

    return base_path + relative_path;
}

std::unique_ptr<slop::Shader> LoadMeshShader(slop::Device& device, slop::ShaderStage stage,
                                             slop::ShaderFormat format, const char* extension) {
    const bool vertex = stage == slop::ShaderStage::VERTEX;
    const std::string path =
        AssetPath(std::string("shaders/mesh.") + (vertex ? "vert." : "frag.") + extension);
    size_t size = 0;
    std::unique_ptr<void, decltype(&SDL_free)> file(SDL_LoadFile(path.c_str(), &size), SDL_free);
    if (!file) {
        slop::log::Error("Cannot load {}: {}", path, SDL_GetError());
        return nullptr;
    }

    const std::span code(static_cast<const std::uint8_t*>(file.get()), size);
    return device.CreateShader(
        stage, format, code, vertex ? "VertexMain" : "FragmentMain",
        slop::ShaderResources{.UniformBuffers = vertex ? 3u : 2u, .Samplers = vertex ? 0u : 1u});
}

std::unique_ptr<slop::GraphicsPipeline> CreateMeshPipeline(slop::Device& device,
                                                           const slop::Swapchain& swapchain,
                                                           slop::CullMode cull_mode) {
    slop::ShaderFormat format;
    const char* extension;
    if (device.SupportsShaderFormat(slop::ShaderFormat::MSL)) {
        format = slop::ShaderFormat::MSL;
        extension = "msl";
    } else if (device.SupportsShaderFormat(slop::ShaderFormat::DXIL)) {
        format = slop::ShaderFormat::DXIL;
        extension = "dxil";
    } else if (device.SupportsShaderFormat(slop::ShaderFormat::SPIRV)) {
        format = slop::ShaderFormat::SPIRV;
        extension = "spv";
    } else {
        slop::log::Fatal("No supported shader format for the mesh");
    }

    auto vertex_shader = LoadMeshShader(device, slop::ShaderStage::VERTEX, format, extension);
    if (!vertex_shader) {
        return nullptr;
    }
    auto fragment_shader = LoadMeshShader(device, slop::ShaderStage::FRAGMENT, format, extension);
    if (!fragment_shader) {
        return nullptr;
    }
    const slop::GraphicsPipelineState state{
        .CullMode = cull_mode,
        .FillMode = slop::FillMode::FILL,
        .Depth =
            slop::DepthState{
                .Format = depth_format,
                .CompareOp = slop::CompareOp::LESS,
                .EnableTest = true,
                .EnableWrite = true,
            },
    };
    return device.CreateGraphicsPipeline(swapchain, *vertex_shader, *fragment_shader,
                                         slop::Vertex::GetLayout(), state);
}

slop::Camera CreateLightCamera(const slop::DirectionalLight& sun) {
    const glm::vec3 center{0.0f};
    const float length = glm::length(sun.SurfaceToLight);
    if (!(length > 0.0f)) {
        slop::log::Fatal("The light camera needs a nonzero sun direction");
    }
    const auto surface_to_sun = sun.SurfaceToLight / length;
    // Looking straight down requires an up vector other than world Y.
    const auto up = std::abs(surface_to_sun.y) > 0.999f ? glm::vec3{0, 0, 1} : glm::vec3{0, 1, 0};
    slop::Camera camera;
    camera.SetPosition(center + surface_to_sun * 10.0f);
    camera.SetRotation(glm::quatLookAtRH(-surface_to_sun, up));
    camera.SetOrthographic(10.0f, 0.1f, 20.0f);
    return camera;
}

void UploadScene(slop::Device& device, slop::UploadBatch& batch,
                 const slop::Texture& white_texture) {
    constexpr std::array<std::uint8_t, 4> white_pixel{255, 255, 255, 255};
    batch.Add(std::as_bytes(std::span{white_pixel}), white_texture);
    auto commands = device.CreateCommandBuffer();
    {
        auto pass = commands->BeginCopyPass();
        batch.Record(device, *pass);
    }
    commands->Submit();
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
};

struct MaterialUniform {
    glm::vec4 BaseColorFactor;
    float Shininess;
    float Padding[3]{};
};

static_assert(sizeof(PointLightUniform) == 32 && sizeof(SpotLightUniform) == 64);
static_assert(offsetof(LightingUniform, PointLights) == 64);
static_assert(offsetof(LightingUniform, SpotLights) == 64 + 32 * max_point_lights);
static_assert(sizeof(MaterialUniform) == 32);

void PushFrameUniforms(slop::CommandBuffer& commands, const slop::Camera& camera,
                       const slop::DirectionalLight& sun,
                       std::span<const slop::PointLight> point_lights,
                       std::span<const slop::SpotLight> spot_lights, bool encode_srgb) {
    if (point_lights.size() > max_point_lights || spot_lights.size() > max_spot_lights) {
        slop::log::Fatal("Lighting uniform supports at most {} point lights and {} spot lights",
                         max_point_lights, max_spot_lights);
    }

    const auto view_projection = camera.GetViewProjectionMatrix();
    const float length = glm::length(sun.SurfaceToLight);
    const auto surface_to_sun = length > 0.0f ? sun.SurfaceToLight / length : glm::vec3{0.0f};
    LightingUniform lighting{};
    lighting.CameraPosition = glm::vec4(camera.GetPosition(), 1.0f);
    lighting.SurfaceToSun = glm::vec4(surface_to_sun, 0.0f);
    lighting.SunColorIntensity = glm::vec4(sun.Color, std::max(sun.Intensity, 0.0f));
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

void DrawModel(slop::CommandBuffer& commands, slop::RenderPass& pass, const slop::Model& model,
               const glm::mat4& world, slop::TextureBinding fallback) {
    model.Bind(pass);
    auto instances = model.GetInstances();
    std::array<glm::mat4, max_instances_per_draw> model_matrices;
    // Use float4x4 for both arrays so C++ and HLSL agree on column padding.
    std::array<glm::mat4, max_instances_per_draw> normal_matrices;
    while (!instances.empty()) {
        const auto mesh_index = instances.front().MeshIndex;
        std::uint32_t count = 0;
        while (count < instances.size() && count < model_matrices.size() &&
               instances[count].MeshIndex == mesh_index) {
            const auto model_to_world = world * instances[count].Transform;
            model_matrices[count] = model_to_world;
            normal_matrices[count] = glm::mat4(glm::inverseTranspose(glm::mat3(model_to_world)));
            ++count;
        }
        // Each draw starts at instance 0, including the next batch of a large mesh group.
        commands.PushVertexUniformData(1, std::as_bytes(std::span(model_matrices).first(count)));
        commands.PushVertexUniformData(2, std::as_bytes(std::span(normal_matrices).first(count)));

        const auto& mesh = model.GetMesh(mesh_index);
        for (const auto& primitive : mesh.Primitives) {
            const auto& material = model.GetMaterial(primitive.MaterialIndex);
            const auto& texture = material.BaseColorImage
                                      ? model.GetTexture(*material.BaseColorImage)
                                      : fallback.Texture;
            const slop::TextureBinding binding{texture, fallback.Sampler};
            pass.BindFragmentSamplers(0, std::span{&binding, 1});
            const MaterialUniform surface{
                .BaseColorFactor = material.BaseColorFactor,
                .Shininess = 32.0f,
            };
            commands.PushFragmentUniformData(1, std::as_bytes(std::span{&surface, 1}));
            pass.DrawIndexed(primitive.IndexCount, mesh.IndexOffset + primitive.FirstIndex,
                             mesh.VertexOffset, count);
        }
        instances = instances.subspan(count);
    }
}

} // namespace

int main(int, char**) {
    try {
        slop::SDLWindow window({
            .Title = "Slop Engine",
            .Width = 1280,
            .Height = 720,
            .Resizable = true,
        });
        slop::SDLInput input(window);
        auto device = slop::CreateDevice(slop::Backend::SDL);
        slop::log::Info("GPU backend: {}", device->GetDriverName());
        auto swapchain = device->CreateSwapchain(window);
        std::unique_ptr<slop::Texture> depth_texture;
        auto data = slop::LoadGltfModel(AssetPath("models/assembly.glb"));
        slop::Model model(*device, data);
        auto ground_data = slop::LoadGltfModel(AssetPath("models/ground.glb"));
        slop::Model ground(*device, ground_data);
        auto white_texture = device->CreateTexture({
            .Width = 1,
            .Height = 1,
            .Format = slop::TextureFormat::RGBA8_SRGB,
            .Usage = slop::TextureUsageFlags::SAMPLED,
        });
        auto sampler = device->CreateSampler({
            .Filter = slop::Filter::LINEAR,
            .AddressMode = slop::AddressMode::REPEAT,
        });
        slop::UploadBatch batch;
        model.QueueUpload(batch, data);
        ground.QueueUpload(batch, ground_data);
        UploadScene(*device, batch, *white_texture);
        data = {};
        ground_data = {};

        // Mirrored nodes reverse winding. Use a two-sided preview for mixed models.
        const bool mirrored =
            std::ranges::any_of(model.GetInstances(), &slop::MeshInstance::Mirrored);
        const auto pipeline = CreateMeshPipeline(
            *device, *swapchain, mirrored ? slop::CullMode::NONE : slop::CullMode::BACK);
        if (!pipeline) {
            return 1;
        }
        slop::Camera camera;
        slop::CameraController controller(camera, input);
        const slop::DirectionalLight sun{
            .SurfaceToLight = {-0.4f, 0.8f, 0.5f},
            .Color = {1.0f, 0.95f, 0.8f},
            .Intensity = 1.0f,
        };
        auto light_camera = CreateLightCamera(sun);
        const auto ground_world = glm::translate(glm::mat4{1.0f}, glm::vec3{0.0f, -1.2f, 0.0f});
        std::vector<slop::PointLight> point_lights{
            {.Position = {1.25f, -0.55f, 1.65f}, .Color = {0.15f, 0.45f, 1.0f}, .Intensity = 1.5f},
            {.Position = {-1.6f, 0.65f, 0.8f}, .Color = {1.0f, 0.25f, 0.08f}, .Intensity = 1.2f},
        };
        std::vector<slop::SpotLight> spot_lights{
            {.Intensity = 8.0f},
        };
        const auto tilt = glm::rotate(glm::mat4(1.0f), glm::radians(25.0f), glm::vec3{1, 0, 0});
        const auto world = glm::rotate(tilt, glm::radians(-35.0f), glm::vec3{0, 1, 0});
        const bool encode_in_shader = !swapchain->EncodesSRGB();
        slop::log::Info("sRGB output encoding: {}",
                        encode_in_shader ? "fragment shader" : "swapchain");
        // Clears bypass the fragment shader. Keep the same displayed background on both paths.
        const glm::vec3 background_srgb{0.2f, 0.3f, 0.4f};
        const auto clear =
            encode_in_shader ? background_srgb : glm::convertSRGBToLinear(background_srgb);
        const slop::ColorAttachment background{.ClearColor = {clear.r, clear.g, clear.b, 1.0f}};

        slop::Timer timer;
        while (true) {
            window.PollEvents();
            if (window.ShouldClose()) {
                break;
            }

            timer.Tick();
            input.Update();
            const bool preview_light = input.GetKeyDown(slop::Key::L);
            if (preview_light) {
                if (input.IsMouseCaptured()) {
                    input.SetMouseCapture(false);
                }
            } else {
                // Limit movement after a pause or a blocking window resize.
                controller.Update(std::min(timer.GetDeltaTime(), 0.1f));
            }

            // The first spotlight in this sample is the camera flashlight.
            if (!spot_lights.empty()) {
                spot_lights.front().Position = camera.GetPosition();
                spot_lights.front().Forward = camera.GetForward();
            }

            auto command_buffer = device->CreateCommandBuffer();
            const auto size = command_buffer->AcquireSwapchainTexture(*swapchain);
            if (size.Width && size.Height) {
                if (!depth_texture || depth_texture->GetWidth() != size.Width ||
                    depth_texture->GetHeight() != size.Height) {
                    depth_texture = device->CreateTexture(slop::TextureDesc{
                        .Width = size.Width,
                        .Height = size.Height,
                        .Format = depth_format,
                        .Usage = slop::TextureUsageFlags::DEPTH_STENCIL_TARGET,
                    });
                }

                auto pass = command_buffer->BeginRenderPass(
                    background, slop::DepthAttachment{.Texture = *depth_texture});
                pass->BindGraphicsPipeline(*pipeline);
                auto& view_camera = preview_light ? light_camera : camera;
                view_camera.SetAspectRatio(pass->GetAspectRatio());
                PushFrameUniforms(*command_buffer, view_camera, sun, point_lights, spot_lights,
                                  encode_in_shader);
                const slop::TextureBinding fallback{*white_texture, *sampler};
                DrawModel(*command_buffer, *pass, model, world, fallback);
                DrawModel(*command_buffer, *pass, ground, ground_world, fallback);
            }
            command_buffer->Submit();

            // Limit polling even when a minimized window has no texture.
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
    } catch (const slop::log::FatalError&) {
        return 1;
    } catch (const std::exception& error) {
        slop::log::Error("{}", error.what());
        return 1;
    }

    return 0;
}
