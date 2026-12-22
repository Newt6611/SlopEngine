#include "engine/rhi/sdl_device.h"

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

#include <stdexcept>
#include <string>

namespace slop {

SDLDevice::SDLDevice() {
    // Non-Metal backends can still run the clear pass without shaders.
    constexpr SDL_GPUShaderFormat formats =
        SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL;
    constexpr bool debug_mode = true;

    device_ = SDL_CreateGPUDevice(formats, debug_mode, nullptr);
    if (!device_) {
        throw std::runtime_error(std::string("GPU device creation failed: ") + SDL_GetError());
    }
}

SDLDevice::~SDLDevice() { SDL_DestroyGPUDevice(device_); }

const char* SDLDevice::get_driver_name() const {
    const char* name = SDL_GetGPUDeviceDriver(device_);
    if (!name) {
        throw std::runtime_error(std::string("GPU driver query failed: ") + SDL_GetError());
    }
    return name;
}

bool SDLDevice::supports_shader_format(ShaderFormat format) const {
    return SDLShader::supports_format(*this, format);
}

std::unique_ptr<Swapchain> SDLDevice::create_swapchain(Window& window) {
    auto* sdl_window = dynamic_cast<SDLWindow*>(&window);
    if (!sdl_window) {
        throw std::invalid_argument("SDL swapchain requires an SDL window");
    }
    return std::make_unique<SDLSwapchain>(*this, *sdl_window);
}

std::unique_ptr<Sampler> SDLDevice::create_sampler(SamplerDesc desc) {
    return std::make_unique<SDLSampler>(*this, desc);
}

std::unique_ptr<Texture> SDLDevice::create_texture(TextureDesc desc) {
    return std::make_unique<SDLTexture>(*this, desc);
}

std::unique_ptr<VertexBuffer> SDLDevice::create_vertex_buffer(std::uint32_t size) {
    return std::make_unique<SDLVertexBuffer>(*this, size);
}

std::unique_ptr<IndexBuffer> SDLDevice::create_index_buffer(std::uint32_t size) {
    return std::make_unique<SDLIndexBuffer>(*this, size);
}

std::unique_ptr<TransferBuffer> SDLDevice::create_transfer_buffer(std::span<const std::byte> data) {
    return std::make_unique<SDLTransferBuffer>(*this, data);
}

std::unique_ptr<Shader> SDLDevice::create_shader(ShaderStage stage, ShaderFormat format,
                                                 std::span<const std::uint8_t> code,
                                                 const char* entry_point,
                                                 ShaderResources resources) {
    return std::make_unique<SDLShader>(*this, stage, format, code, entry_point, resources);
}

std::unique_ptr<GraphicsPipeline> SDLDevice::create_graphics_pipeline(const Swapchain& swapchain,
                                                                      const Shader& vertex_shader,
                                                                      const Shader& fragment_shader,
                                                                      VertexLayout layout,
                                                                      GraphicsPipelineState state) {
    return std::make_unique<SDLGraphicsPipeline>(
        *this, sdl_resource<SDLSwapchain>(swapchain, *this),
        sdl_resource<SDLShader>(vertex_shader, *this),
        sdl_resource<SDLShader>(fragment_shader, *this), layout, state);
}

std::unique_ptr<CommandBuffer> SDLDevice::create_command_buffer() {
    return std::make_unique<SDLCommandBuffer>(*this);
}

} // namespace slop
