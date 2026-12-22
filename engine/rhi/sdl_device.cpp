#include "engine/rhi/sdl_device.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_command_buffer.h"
#include "engine/rhi/sdl_graphics_pipeline.h"
#include "engine/rhi/sdl_index_buffer.h"
#include "engine/rhi/sdl_resource.h"
#include "engine/rhi/sdl_sampler.h"
#include "engine/rhi/sdl_shader.h"
#include "engine/rhi/sdl_swapchain.h"
#include "engine/rhi/sdl_texture.h"
#include "engine/rhi/sdl_transfer_buffer.h"
#include "engine/rhi/sdl_vertex_buffer.h"
#include "engine/window/sdl_window.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

SDLDevice::SDLDevice() {
    // Non-Metal backends can still run the clear pass without shaders.
    constexpr SDL_GPUShaderFormat formats =
        SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL;
    constexpr bool debug_mode = true;

    device_ = SDL_CreateGPUDevice(formats, debug_mode, nullptr);
    if (!device_) {
        log::Fatal("GPU device creation failed: {}", SDL_GetError());
    }
}

SDLDevice::~SDLDevice() { SDL_DestroyGPUDevice(device_); }

const char* SDLDevice::GetDriverName() const {
    const char* name = SDL_GetGPUDeviceDriver(device_);
    if (!name) {
        log::Warn("GPU driver query failed: {}", SDL_GetError());
        return "unknown";
    }
    return name;
}

bool SDLDevice::SupportsShaderFormat(ShaderFormat format) const {
    return SDLShader::SupportsFormat(*this, format);
}

std::unique_ptr<Swapchain> SDLDevice::CreateSwapchain(Window& window) {
    auto* sdl_window = dynamic_cast<SDLWindow*>(&window);
    if (!sdl_window) {
        log::Fatal("SDL swapchain requires an SDL window");
    }
    return std::make_unique<SDLSwapchain>(*this, *sdl_window);
}

std::unique_ptr<Sampler> SDLDevice::CreateSampler(SamplerDesc desc) {
    return std::make_unique<SDLSampler>(*this, desc);
}

std::unique_ptr<Texture> SDLDevice::CreateTexture(TextureDesc desc) {
    return std::make_unique<SDLTexture>(*this, desc);
}

std::unique_ptr<VertexBuffer> SDLDevice::CreateVertexBuffer(std::uint32_t size) {
    return std::make_unique<SDLVertexBuffer>(*this, size);
}

std::unique_ptr<IndexBuffer> SDLDevice::CreateIndexBuffer(std::uint32_t size) {
    return std::make_unique<SDLIndexBuffer>(*this, size);
}

std::unique_ptr<TransferBuffer> SDLDevice::CreateTransferBuffer(std::uint32_t size) {
    return std::make_unique<SDLTransferBuffer>(*this, size);
}

std::unique_ptr<Shader> SDLDevice::CreateShader(ShaderStage stage, ShaderFormat format,
                                                std::span<const std::uint8_t> code,
                                                const char* entry_point,
                                                ShaderResources resources) {
    return std::make_unique<SDLShader>(*this, stage, format, code, entry_point, resources);
}

std::unique_ptr<GraphicsPipeline> SDLDevice::CreateGraphicsPipeline(const Swapchain& swapchain,
                                                                    const Shader& vertex_shader,
                                                                    const Shader& fragment_shader,
                                                                    VertexLayout layout,
                                                                    GraphicsPipelineState state) {
    return std::make_unique<SDLGraphicsPipeline>(*this, SDLResource<SDLSwapchain>(swapchain, *this),
                                                 SDLResource<SDLShader>(vertex_shader, *this),
                                                 SDLResource<SDLShader>(fragment_shader, *this),
                                                 layout, state);
}

std::unique_ptr<CommandBuffer> SDLDevice::CreateCommandBuffer() {
    return std::make_unique<SDLCommandBuffer>(*this);
}

} // namespace slop
