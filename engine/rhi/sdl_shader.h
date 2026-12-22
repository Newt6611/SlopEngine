#pragma once

#include "engine/rhi/shader.h"

#include <cstdint>
#include <span>

struct SDL_GPUShader;

namespace slop {

class SDLDevice;

class SDLShader final : public Shader {
public:
    SDLShader(SDLDevice& device, ShaderStage stage, ShaderFormat format,
              std::span<const std::uint8_t> code, const char* entry_point,
              std::uint32_t uniform_buffer_count = 0);
    ~SDLShader() override;

    SDLShader(const SDLShader&) = delete;
    SDLShader& operator=(const SDLShader&) = delete;

    [[nodiscard]] ShaderStage get_stage() const override { return stage_; }
    [[nodiscard]] SDL_GPUShader* get_native_shader() const { return shader_; }
    [[nodiscard]] static bool supports_format(const SDLDevice& device, ShaderFormat format);

    [[nodiscard]] const SDLDevice& get_device() const { return device_; }

private:
    SDLDevice& device_;
    ShaderStage stage_;
    SDL_GPUShader* shader_ = nullptr;
};

} // namespace slop
