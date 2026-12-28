#include "engine/rhi/sdl_shader.h"

#include "engine/core/logger.h"
#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

namespace slop {

namespace {

SDL_GPUShaderFormat ToSDLFormat(ShaderFormat format) {
    switch (format) {
    case ShaderFormat::MSL:
        return SDL_GPU_SHADERFORMAT_MSL;
    case ShaderFormat::SPIRV:
        return SDL_GPU_SHADERFORMAT_SPIRV;
    case ShaderFormat::DXIL:
        return SDL_GPU_SHADERFORMAT_DXIL;
    case ShaderFormat::WGSL:
        return SDL_GPU_SHADERFORMAT_INVALID;
    }
    log::Fatal("Unknown shader format");
}

} // namespace

bool SDLShader::SupportsFormat(const SDLDevice& device, ShaderFormat format) {
    return (SDL_GetGPUShaderFormats(device.GetNativeDevice()) & ToSDLFormat(format)) != 0;
}

SDLShader::SDLShader(SDLDevice& device, ShaderStage stage, ShaderFormat format,
                     std::span<const std::uint8_t> code, const char* entry_point,
                     ShaderResources resources)
    : device_(device), stage_(stage) {
    if (!SupportsFormat(device, format)) {
        log::Fatal("Shader format unsupported by this GPU backend");
    }

    SDL_GPUShaderCreateInfo info{};
    info.code = code.data();
    info.code_size = code.size_bytes();
    info.entrypoint = entry_point;
    info.format = ToSDLFormat(format);
    info.num_uniform_buffers = resources.UniformBuffers;
    info.num_samplers = resources.Samplers;
    info.stage =
        stage == ShaderStage::VERTEX ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;

    shader_ = SDL_CreateGPUShader(device_.GetNativeDevice(), &info);
    if (!shader_) {
        log::Fatal("Failed to create shader {}: {}", entry_point, SDL_GetError());
    }
}

SDLShader::~SDLShader() { SDL_ReleaseGPUShader(device_.GetNativeDevice(), shader_); }

} // namespace slop
