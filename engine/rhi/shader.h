#pragma once

namespace slop {

enum class ShaderStage { VERTEX, FRAGMENT };
enum class ShaderFormat { MSL, SPIRV, DXIL };

class Shader {
public:
    virtual ~Shader() = default;
    [[nodiscard]] virtual ShaderStage get_stage() const = 0;
};

} // namespace slop
