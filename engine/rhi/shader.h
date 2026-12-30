#pragma once

#include <cstdint>

namespace slop {

enum class ShaderStage { VERTEX, FRAGMENT };
enum class ShaderFormat { MSL, SPIRV, DXIL, WGSL };

struct ShaderResources {
    std::uint32_t UniformBuffers = 0;
    std::uint32_t Samplers = 0;
    // Texture.Load bindings follow the combined texture/sampler pairs.
    std::uint32_t Textures = 0;
};

class Shader {
public:
    virtual ~Shader() = default;
    [[nodiscard]] virtual ShaderStage GetStage() const = 0;
};

} // namespace slop
