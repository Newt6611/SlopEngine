#pragma once

#include "engine/rhi/shader.h"

#include <slang-com-ptr.h>
#include <slang.h>

#include <filesystem>
#include <memory>

namespace slop {

class Device;

// One session per device format lets both stages share a parsed Slang module.
class ShaderCompiler final {
public:
    explicit ShaderCompiler(Device& device);
    [[nodiscard]] std::unique_ptr<Shader> Compile(const std::filesystem::path& path,
                                                  ShaderStage stage, ShaderResources resources);

private:
    Device& device_;
    ShaderFormat format_;
    Slang::ComPtr<slang::IGlobalSession> global_;
    Slang::ComPtr<slang::ISession> session_;
};

} // namespace slop
