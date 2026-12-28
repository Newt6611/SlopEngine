#include "engine/assets/asset_manager.h"
#include "engine/core/logger.h"
#include "engine/rhi/device.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_main.h>

#include <chrono>
#include <string_view>
#include <thread>

int main(int argc, char** argv) try {
    using namespace slop;
    const bool sdl = argc == 2 && std::string_view(argv[1]) == "--sdl";
    SDLWindow window({.Title = sdl ? "Slop RHI - SDL GPU" : "Slop RHI - Dawn",
                      .Width = 800,
                      .Height = 500,
                      .Resizable = true,
                      .HighPixelDensity = true});
    auto device = CreateDevice(sdl ? Backend::SDL : Backend::Dawn);
    auto swapchain = device->CreateSwapchain(window);
    AssetManager assets(*device);
    const auto& vertex = assets.LoadShader("triangle", ShaderStage::VERTEX);
    const auto& fragment = assets.LoadShader("triangle", ShaderStage::FRAGMENT);
    auto pipeline = device->CreateGraphicsPipeline(swapchain.get(), vertex, fragment, {});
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
            pass->Draw(3);
        }
        commands->Submit();
        if (!size.Width || !size.Height)
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
} catch (const slop::log::FatalError&) {
    return 1;
}
