#include "engine/rhi/sdl_shader.h"

#include "engine/rhi/sdl_device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>

#include <stdexcept>
#include <string>

namespace slop {

namespace {

SDL_GPUShaderFormat to_sdl_format(ShaderFormat format) {
    switch (format) {
    case ShaderFormat::MSL:
        return SDL_GPU_SHADERFORMAT_MSL;
    case ShaderFormat::SPIRV:
        return SDL_GPU_SHADERFORMAT_SPIRV;
    case ShaderFormat::DXIL:
        return SDL_GPU_SHADERFORMAT_DXIL;
    }
    throw std::invalid_argument("Unknown shader format");
}

} // namespace

bool SDLShader::supports_format(const SDLDevice& device, ShaderFormat format) {
    return (SDL_GetGPUShaderFormats(device.get_native_device()) & to_sdl_format(format)) != 0;
}

SDLShader::SDLShader(SDLDevice& device, ShaderStage stage, ShaderFormat format,
                     std::span<const std::uint8_t> code, const char* entry_point,
                     ShaderResources resources)
    : device_(device), stage_(stage) {
    if (!supports_format(device, format)) {
        throw std::invalid_argument("Shader format unsupported by this GPU backend");
    }

    SDL_GPUShaderCreateInfo info{};
    info.code = code.data();
    info.code_size = code.size_bytes();
    info.entrypoint = entry_point;
    info.format = to_sdl_format(format);
    info.num_uniform_buffers = resources.uniform_buffers;
    info.num_samplers = resources.samplers;
    info.stage =
        stage == ShaderStage::VERTEX ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;

    shader_ = SDL_CreateGPUShader(device_.get_native_device(), &info);
    if (!shader_) {
        throw std::runtime_error(std::string("Failed to create shader ") + entry_point + ": " +
                                 SDL_GetError());
    }
}

SDLShader::~SDLShader() { SDL_ReleaseGPUShader(device_.get_native_device(), shader_); }

} // namespace slop
