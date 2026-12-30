#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/renderer/forward_render_pipeline.h"
#include "engine/renderer/material.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/renderer.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <span>
#include <string_view>
#include <thread>

namespace {

enum class MeshPreview { Assembly, Material, Lighting };

void RunMesh(slop::Window& window, slop::Device& device, const slop::Swapchain& swapchain,
             slop::AssetManager& assets, MeshPreview mode) {
    using namespace slop;
    const bool ball = mode != MeshPreview::Assembly;
    const bool lit = mode == MeshPreview::Lighting;
    const auto& model = assets.LoadModel(ball ? "models/shader_ball.glb" : "models/assembly.glb");
    assets.UploadPending();
    auto sampler =
        device.CreateSampler({.Filter = Filter::LINEAR, .AddressMode = AddressMode::REPEAT});
    auto white =
        device.CreateTexture({1, 1, TextureFormat::RGBA8_SRGB, TextureUsageFlags::SAMPLED});
    constexpr std::uint8_t pixel[] = {255, 255, 255, 255};
    UploadBatch upload;
    upload.Add(std::as_bytes(std::span(pixel)), *white);
    upload.Submit(device);
    const TextureBinding fallback{*white, *sampler};
    const auto& vertex = assets.LoadShader("mesh", ShaderStage::VERTEX, {.UniformBuffers = 3});
    const auto& fragment =
        assets.LoadShader(lit ? "mesh_no_shadows" : "mesh_normals", ShaderStage::FRAGMENT,
                          {.UniformBuffers = lit ? 2u : 1u, .Samplers = 2});
    const auto layout = lit ? lit_material_layout : mesh_preview_layout;
    RenderScene scene;
    if (lit) {
        scene.Sun = DirectionalLight{
            .SurfaceToLight = {-0.4f, 0.8f, 0.5f}, .Color = {1.f, 0.95f, 0.8f}, .Intensity = 0.85f};
        scene.PointLights.push_back(
            {.Position = {1.25f, -0.55f, 1.65f}, .Color = {0.15f, 0.45f, 1.f}, .Intensity = 1.5f});
        scene.SpotLights.push_back({.Position = {-1.6f, 0.65f, 2.f},
                                    .Forward = glm::normalize(glm::vec3{1.3f, -0.5f, -1.3f}),
                                    .Color = {1.f, 0.3f, 0.1f},
                                    .Intensity = 2.f});
    }
    constexpr auto depth_format = TextureFormat::DEPTH16_UNORM;
    auto pipeline = device.CreateGraphicsPipeline(
        &swapchain, vertex, fragment, Vertex::GetLayout(),
        {.CullMode = CullMode::BACK, .Depth = DepthState{depth_format}});
    std::unique_ptr<Texture> depth;
    Camera camera;
    camera.SetPerspective(glm::radians(45.f), 0.1f, 50.f);
    camera.SetPosition({0.f, 0.f, ball ? 3.7f : 4.8f});
    const auto start = std::chrono::steady_clock::now();
    while (true) {
        window.PollEvents();
        device.ProcessEvents();
        if (window.ShouldClose())
            return;
        auto commands = device.CreateCommandBuffer();
        const auto size = commands->AcquireSwapchainTexture(swapchain);
        if (size.Width && size.Height) {
            if (!depth || depth->GetWidth() != size.Width || depth->GetHeight() != size.Height)
                depth = device.CreateTexture({size.Width, size.Height, depth_format,
                                              TextureUsageFlags::DEPTH_STENCIL_TARGET});
            auto pass = commands->BeginRenderPass(
                ColorAttachment{.ClearColor = {0.009f, 0.014f, 0.036f, 1.f}},
                DepthAttachment{*depth});
            pass->BindGraphicsPipeline(*pipeline);
            camera.SetAspectRatio(pass->GetAspectRatio());
            if (lit) {
                PushMeshFrameUniforms(*commands, camera, scene, !swapchain.EncodesSRGB());
            } else {
                const auto vp = camera.GetViewProjectionMatrix();
                commands->PushVertexUniformData(0, std::as_bytes(std::span{&vp, 1}));
            }
            const float time =
                std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
            auto transform = glm::rotate(glm::mat4(1.f), 0.36f, {1.f, 0.f, 0.f});
            transform = glm::rotate(transform, 0.65f * std::sin(time), {0.f, 1.f, 0.f});
            model.Draw(*commands, *pass, transform, [&](const MaterialData& material) {
                layout.Bind(*commands, *pass, model, material, fallback);
            });
        }
        commands->Submit();
        if (!size.Width || !size.Height)
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

void RunSprites(slop::Window& window, slop::Device& device, const slop::Swapchain& swapchain,
                slop::AssetManager& assets) {
    using namespace slop;
    Renderer renderer(device, swapchain, assets, std::make_unique<RenderPipeline2D>());
    constexpr TextureDesc desc{2, 2, TextureFormat::RGBA8_SRGB, TextureUsageFlags::SAMPLED};
    auto warm = device.CreateTexture(desc);
    auto cool = device.CreateTexture(desc);
    constexpr std::uint8_t sunset[][4] = {
        {255, 90, 36, 255}, {255, 202, 58, 255}, {255, 202, 58, 255}, {255, 90, 36, 255}};
    constexpr std::uint8_t ocean[][4] = {
        {24, 226, 196, 255}, {100, 68, 255, 255}, {100, 68, 255, 255}, {24, 226, 196, 255}};
    UploadBatch upload;
    upload.Add(std::as_bytes(std::span(sunset)), *warm);
    upload.Add(std::as_bytes(std::span(ocean)), *cool);
    upload.Submit(device);

    RenderScene scene;
    scene.SpriteItems = {
        {.ModelToWorld = glm::translate(glm::mat4(1.f), {-0.6f, 0.2f, 0.f}),
         .Size = {2.f, 2.f},
         .Texture = warm.get()},
        {.ModelToWorld = glm::translate(glm::mat4(1.f), {0.6f, -0.2f, 0.f}),
         .Size = {2.f, 2.f},
         .Color = {1.f, 1.f, 1.f, 0.65f},
         .Texture = cool.get()},
    };
    Camera camera;
    camera.SetOrthographic(4.f, 0.1f, 10.f);
    const auto start = std::chrono::steady_clock::now();
    while (true) {
        window.PollEvents();
        device.ProcessEvents();
        if (window.ShouldClose())
            return;
        const float time =
            std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
        camera.SetPosition({0.35f * std::sin(time), 0.f, 1.f});
        renderer.Render(scene, camera);
        if (!renderer.GetLastFrameStats().RenderPasses)
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
}

} // namespace

int main(int argc, char** argv) try {
    using namespace slop;
    const std::span args(argv + 1, argc - 1);
    const auto has = [&](std::string_view option) {
        return std::ranges::find(args, option) != args.end();
    };
    const bool triangle = has("--triangle");
    SDLWindow window({.Title = "Slop RHI - Dawn",
                      .Width = 800,
                      .Height = 500,
                      .Resizable = true,
                      .HighPixelDensity = true});
    auto device = CreateDevice();
    auto swapchain = device->CreateSwapchain(window);
    AssetManager assets(*device);
    if (has("--sprites")) {
        RunSprites(window, *device, *swapchain, assets);
        return 0;
    }
    if (has("--lighting") || has("--material") || has("--mesh")) {
        const auto mode = has("--lighting")   ? MeshPreview::Lighting
                          : has("--material") ? MeshPreview::Material
                                              : MeshPreview::Assembly;
        RunMesh(window, *device, *swapchain, assets, mode);
        return 0;
    }
    const char* shader = triangle ? "triangle" : "quad";
    const auto uniforms = triangle ? 0u : 1u;
    const auto& vertex =
        assets.LoadShader(shader, ShaderStage::VERTEX, {.UniformBuffers = uniforms});
    const auto& fragment =
        assets.LoadShader(shader, ShaderStage::FRAGMENT,
                          {.UniformBuffers = uniforms, .Samplers = triangle ? 0u : 1u});

    struct Vertex {
        float Position[2];
        float UV[2];
    };
    constexpr Vertex vertices[] = {
        {{-0.5f, 0.65f}, {0.f, 0.f}},
        {{-0.5f, -0.65f}, {0.f, 1.f}},
        {{0.5f, -0.65f}, {1.f, 1.f}},
        {{0.5f, 0.65f}, {1.f, 0.f}},
    };
    constexpr std::uint8_t pixels[][4] = {
        {255, 90, 36, 255},
        {255, 202, 58, 255},
        {24, 226, 196, 255},
        {100, 68, 255, 255},
    };
    constexpr std::uint16_t indices[] = {0, 1, 2, 0, 2, 3};
    constexpr VertexAttribute attributes[] = {
        {0, VertexFormat::FLOAT2, offsetof(Vertex, Position)},
        {1, VertexFormat::FLOAT2, offsetof(Vertex, UV)},
    };
    std::unique_ptr<Buffer> vertex_buffer;
    std::unique_ptr<Buffer> index_buffer;
    std::unique_ptr<Texture> texture;
    std::unique_ptr<Sampler> sampler;
    VertexLayout layout{};
    if (!triangle) {
        layout = {sizeof(Vertex), attributes};
        vertex_buffer =
            device->CreateBuffer({.Size = sizeof(vertices),
                                  .Usage = BufferUsageFlags::VERTEX | BufferUsageFlags::COPY_DST});
        index_buffer =
            device->CreateBuffer({.Size = sizeof(indices),
                                  .Usage = BufferUsageFlags::INDEX | BufferUsageFlags::COPY_DST});
        texture =
            device->CreateTexture({2, 2, TextureFormat::RGBA8_SRGB, TextureUsageFlags::SAMPLED});
        sampler = device->CreateSampler({});
        UploadBatch upload;
        upload.Add(std::as_bytes(std::span(pixels)), *texture);
        upload.Add(std::as_bytes(std::span(vertices)), *vertex_buffer);
        upload.Add(std::as_bytes(std::span(indices)), *index_buffer);
        upload.Submit(*device);
    }
    auto pipeline = device->CreateGraphicsPipeline(swapchain.get(), vertex, fragment, layout);
    const auto start = std::chrono::steady_clock::now();
    TextureSize previous{};
    while (true) {
        window.PollEvents();
        device->ProcessEvents();
        if (window.ShouldClose())
            return 0;
        auto commands = device->CreateCommandBuffer();
        const auto size = commands->AcquireSwapchainTexture(*swapchain);
        if (size.Width != previous.Width || size.Height != previous.Height) {
            log::Info("Drawable {}x{}, sRGB {}", size.Width, size.Height, swapchain->EncodesSRGB());
            previous = size;
        }
        if (size.Width && size.Height) {
            auto pass = commands->BeginRenderPass(
                ColorAttachment{.ClearColor = {0.009f, 0.014f, 0.036f, 1.0f}});
            pass->BindGraphicsPipeline(*pipeline);
            if (triangle) {
                pass->Draw(3);
            } else {
                pass->BindVertexBuffer(*vertex_buffer);
                pass->BindIndexBuffer(*index_buffer);
                const TextureBinding binding{*texture, *sampler};
                pass->BindFragmentSamplers(0, std::span{&binding, 1});
                const float time =
                    std::chrono::duration<float>(std::chrono::steady_clock::now() - start).count();
                const float transform[] = {1.f, 1.f, 0.3f * std::sin(time), 0.f};
                const float tint[] = {1.f, 0.75f + 0.25f * std::cos(time * 2.f), 1.f, 1.f};
                commands->PushVertexUniformData(0, std::as_bytes(std::span(transform)));
                commands->PushFragmentUniformData(0, std::as_bytes(std::span(tint)));
                pass->DrawIndexed(std::size(indices));
            }
        }
        commands->Submit();
        if (!size.Width || !size.Height)
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
} catch (const slop::log::FatalError&) {
    return 1;
}
