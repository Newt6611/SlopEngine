#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <span>
#include <string_view>
#include <thread>

int main(int argc, char** argv) try {
    using namespace slop;
    const std::span args(argv + 1, argc - 1);
    const bool sdl = std::ranges::find(args, std::string_view("--sdl")) != args.end();
    const bool triangle = std::ranges::find(args, std::string_view("--triangle")) != args.end();
    SDLWindow window({.Title = sdl ? "Slop RHI - SDL GPU" : "Slop RHI - Dawn",
                      .Width = 800,
                      .Height = 500,
                      .Resizable = true,
                      .HighPixelDensity = true});
    auto device = CreateDevice(sdl ? Backend::SDL : Backend::Dawn);
    auto swapchain = device->CreateSwapchain(window);
    AssetManager assets(*device);
    const char* shader = triangle ? "triangle" : "quad";
    const auto& vertex = assets.LoadShader(shader, ShaderStage::VERTEX);
    const auto& fragment = assets.LoadShader(shader, ShaderStage::FRAGMENT);

    struct Vertex {
        float Position[2];
        float Color[3];
    };
    constexpr Vertex vertices[] = {
        {{-0.5f, 0.65f}, {1.0f, 0.30f, 0.06f}},
        {{-0.5f, -0.65f}, {0.01f, 0.88f, 0.78f}},
        {{0.5f, -0.65f}, {0.38f, 0.07f, 1.0f}},
        {{0.5f, 0.65f}, {1.0f, 0.10f, 0.34f}},
    };
    constexpr std::uint16_t indices[] = {0, 1, 2, 0, 2, 3};
    constexpr VertexAttribute attributes[] = {
        {0, VertexFormat::FLOAT2, offsetof(Vertex, Position)},
        {1, VertexFormat::FLOAT3, offsetof(Vertex, Color)},
    };
    std::unique_ptr<VertexBuffer> vertex_buffer;
    std::unique_ptr<IndexBuffer> index_buffer;
    VertexLayout layout{};
    if (!triangle) {
        layout = {sizeof(Vertex), attributes};
        vertex_buffer = device->CreateVertexBuffer(sizeof(vertices));
        index_buffer = device->CreateIndexBuffer(sizeof(indices));
        UploadBatch upload;
        upload.Add(std::as_bytes(std::span(vertices)), *vertex_buffer);
        upload.Add(std::as_bytes(std::span(indices)), *index_buffer);
        upload.Submit(*device);
    }
    auto pipeline = device->CreateGraphicsPipeline(swapchain.get(), vertex, fragment, layout);
    TextureSize previous{};
    while (true) {
        window.PollEvents();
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
