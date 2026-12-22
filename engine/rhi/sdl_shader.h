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
              ShaderResources resources = {});
    ~SDLShader() override;

    SDLShader(const SDLShader&) = delete;
    SDLShader& operator=(const SDLShader&) = delete;

    [[nodiscard]] ShaderStage GetStage() const override { return stage_; }
    [[nodiscard]] SDL_GPUShader* GetNativeShader() const { return shader_; }
    [[nodiscard]] static bool SupportsFormat(const SDLDevice& device, ShaderFormat format);

    [[nodiscard]] const SDLDevice& GetDevice() const { return device_; }

private:
    SDLDevice& device_;
    ShaderStage stage_;
    SDL_GPUShader* shader_ = nullptr;
};

} // namespace slop
