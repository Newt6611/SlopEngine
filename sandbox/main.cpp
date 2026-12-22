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

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <span>
#include <string>
#include <thread>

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
    return device.CreateShader(stage, format, code, vertex ? "VertexMain" : "FragmentMain",
                               slop::ShaderResources{.UniformBuffers = vertex ? 3u : 2u});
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

void UploadModel(slop::Device& device, const slop::Model& model, const slop::ModelData& data) {
    slop::UploadBatch batch;
    model.QueueUpload(batch, data);
    auto commands = device.CreateCommandBuffer();
    {
        auto pass = commands->BeginCopyPass();
        batch.Record(device, *pass);
    }
    commands->Submit();
}

struct LightingUniform {
    glm::vec4 CameraPosition;
    glm::vec4 SurfaceToSun;
    glm::vec4 SunColorIntensity;
    glm::vec4 PointPosition;
    glm::vec4 PointColorIntensity;
    glm::vec4 SpotPosition;
    glm::vec4 SpotForward;
    glm::vec4 SpotColorIntensity;
    glm::vec4 SpotCutoffCos;
};

struct MaterialUniform {
    glm::vec4 BaseColorFactor;
    float Shininess;
    float Padding[3]{};
};

static_assert(sizeof(LightingUniform) == 144 && sizeof(MaterialUniform) == 32);

void PushFrameUniforms(slop::CommandBuffer& commands, const slop::Camera& camera,
                       const slop::DirectionalLight& sun, const slop::PointLight& point,
                       const slop::SpotLight& spot) {
    const auto view_projection = camera.GetViewProjectionMatrix();
    const float length = glm::length(sun.SurfaceToLight);
    const auto surface_to_sun = length > 0.0f ? sun.SurfaceToLight / length : glm::vec3{0.0f};
    const float outer = std::clamp(spot.OuterCutoffDegrees, 0.0f, 90.0f);
    const float inner = std::clamp(spot.InnerCutoffDegrees, 0.0f, outer);
    const LightingUniform lighting{
        .CameraPosition = glm::vec4(camera.GetPosition(), 1.0f),
        .SurfaceToSun = glm::vec4(surface_to_sun, 0.0f),
        .SunColorIntensity = glm::vec4(sun.Color, std::max(sun.Intensity, 0.0f)),
        .PointPosition = glm::vec4(point.Position, 1.0f),
        .PointColorIntensity = glm::vec4(point.Color, std::max(point.Intensity, 0.0f)),
        .SpotPosition = glm::vec4(spot.Position, 1.0f),
        .SpotForward = glm::vec4(spot.Forward, 0.0f),
        .SpotColorIntensity = glm::vec4(spot.Color, std::max(spot.Intensity, 0.0f)),
        .SpotCutoffCos =
            glm::vec4(glm::cos(glm::radians(inner)), glm::cos(glm::radians(outer)), 0.0f, 0.0f),
    };
    commands.PushVertexUniformData(0, std::as_bytes(std::span{&view_projection, 1}));
    commands.PushFragmentUniformData(0, std::as_bytes(std::span{&lighting, 1}));
}

void DrawModel(slop::CommandBuffer& commands, slop::RenderPass& pass, const slop::Model& model,
               const glm::mat4& world) {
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
        UploadModel(*device, model, data);
        data = {};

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
        const slop::PointLight point{
            .Position = {1.25f, -0.55f, 1.65f},
            .Color = {0.15f, 0.45f, 1.0f},
            .Intensity = 1.5f,
        };
        slop::SpotLight flashlight{
            .Intensity = 8.0f,
        };
        const auto tilt = glm::rotate(glm::mat4(1.0f), glm::radians(25.0f), glm::vec3{1, 0, 0});
        const auto world = glm::rotate(tilt, glm::radians(-35.0f), glm::vec3{0, 1, 0});
        constexpr slop::ColorAttachment background{.ClearColor = {0.2f, 0.3f, 0.4f, 1.0f}};

        slop::Timer timer;
        while (true) {
            window.PollEvents();
            if (window.ShouldClose()) {
                break;
            }

            timer.Tick();
            input.Update();
            // Limit movement after a pause or a blocking window resize.
            controller.Update(std::min(timer.GetDeltaTime(), 0.1f));

            flashlight.Position = camera.GetPosition();
            flashlight.Forward = camera.GetForward();

            auto command_buffer = device->CreateCommandBuffer();
            const auto size = command_buffer->AcquireSwapchainTexture(*swapchain);
            if (size.Width && size.Height) {
                if (!depth_texture || depth_texture->GetWidth() != size.Width ||
                    depth_texture->GetHeight() != size.Height) {
                    depth_texture = device->CreateTexture(slop::TextureDesc{
                        .Width = size.Width,
                        .Height = size.Height,
                        .Format = depth_format,
                        .Usage = slop::TextureUsage::DEPTH_STENCIL_TARGET,
                    });
                }

                auto pass = command_buffer->BeginRenderPass(
                    background, slop::DepthAttachment{.Texture = *depth_texture});
                pass->BindGraphicsPipeline(*pipeline);
                camera.SetAspectRatio(pass->GetAspectRatio());
                PushFrameUniforms(*command_buffer, camera, sun, point, flashlight);
                DrawModel(*command_buffer, *pass, model, world);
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
