#pragma once

#include <cstdint>

namespace slop {

enum class ShaderStage { VERTEX, FRAGMENT };
enum class ShaderFormat { MSL, SPIRV, DXIL };

struct ShaderResources {
    std::uint32_t uniform_buffers = 0;
    std::uint32_t samplers = 0;
};

class Shader {
public:
    virtual ~Shader() = default;
    [[nodiscard]] virtual ShaderStage get_stage() const = 0;
};

} // namespace slop
