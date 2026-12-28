#include "engine/assets/shader_compiler.h"

#include "engine/core/logger.h"
#include "engine/rhi/device.h"

#include <cstdint>
#include <span>
#include <string>

namespace slop {

ShaderCompiler::ShaderCompiler(Device& device) : device_(device) {
    if (SLANG_FAILED(slang::createGlobalSession(global_.writeRef()))) {
        log::Fatal("Cannot initialize Slang");
    }

    // Emit SPIR-V directly without depending on the optional slang-glslang optimizer.
    const slang::CompilerOptionEntry no_spirv_opt{slang::CompilerOptionName::Optimization,
                                                  {.intValue0 = SLANG_OPTIMIZATION_LEVEL_NONE}};
    slang::TargetDesc target{};
    if (device.SupportsShaderFormat(ShaderFormat::WGSL)) {
        format_ = ShaderFormat::WGSL;
        target.format = SLANG_WGSL;
    } else if (device.SupportsShaderFormat(ShaderFormat::MSL)) {
        format_ = ShaderFormat::MSL;
        target.format = SLANG_METAL;
    } else if (device.SupportsShaderFormat(ShaderFormat::DXIL)) {
        format_ = ShaderFormat::DXIL;
        target.format = SLANG_DXIL;
        target.profile = global_->findProfile("sm_6_0");
    } else if (device.SupportsShaderFormat(ShaderFormat::SPIRV)) {
        format_ = ShaderFormat::SPIRV;
        target.format = SLANG_SPIRV;
        target.profile = global_->findProfile("spirv_1_3");
        target.compilerOptionEntries = &no_spirv_opt;
        target.compilerOptionEntryCount = 1;
    } else {
        log::Fatal("No supported shader format for {}", device.GetDriverName());
    }

    // WGSL assigns separate bindings to each texture and sampler.
    const slang::PreprocessorMacroDesc webgpu{"SLOP_WEBGPU", "1"};
    slang::SessionDesc desc{};
    if (format_ == ShaderFormat::WGSL) {
        desc.preprocessorMacros = &webgpu;
        desc.preprocessorMacroCount = 1;
    }
    desc.targets = &target;
    desc.targetCount = 1;
    desc.defaultMatrixLayoutMode = SLANG_MATRIX_LAYOUT_COLUMN_MAJOR;
    if (SLANG_FAILED(global_->createSession(desc, session_.writeRef()))) {
        log::Fatal("Cannot create a Slang session for {}", device.GetDriverName());
    }
}

std::unique_ptr<Shader> ShaderCompiler::Compile(const std::filesystem::path& path,
                                                ShaderStage stage, ShaderResources resources) {
    const auto file = path.string();
    const char* entry = stage == ShaderStage::VERTEX ? "VertexMain" : "FragmentMain";
    Slang::ComPtr<slang::IBlob> diagnostics;
    auto check = [&](bool success) {
        const char* message =
            diagnostics ? static_cast<const char*>(diagnostics->getBufferPointer()) : "";
        if (!success) {
            log::Fatal("Slang compilation failed for {} ({}): {}", file, entry, message);
        }
        if (*message) {
            log::Warn("{}", message);
        }
    };

    auto* module = session_->loadModule(file.c_str(), diagnostics.writeRef());
    check(module != nullptr);
    Slang::ComPtr<slang::IEntryPoint> function;
    if (SLANG_FAILED(module->findEntryPointByName(entry, function.writeRef()))) {
        log::Fatal("Missing shader entry point {} in {}", entry, file);
    }

    // Link only the requested stage so each shader has one entry point.
    slang::IComponentType* parts[] = {module, function.get()};
    Slang::ComPtr<slang::IComponentType> program;
    check(SLANG_SUCCEEDED(session_->createCompositeComponentType(parts, 2, program.writeRef(),
                                                                 diagnostics.writeRef())));
    Slang::ComPtr<slang::IComponentType> linked;
    check(SLANG_SUCCEEDED(program->link(linked.writeRef(), diagnostics.writeRef())));
    Slang::ComPtr<slang::IBlob> code;
    check(
        SLANG_SUCCEEDED(linked->getEntryPointCode(0, 0, code.writeRef(), diagnostics.writeRef())));

    const std::span bytes(static_cast<const std::uint8_t*>(code->getBufferPointer()),
                          code->getBufferSize());
    // Slang exports SPIR-V entry points as "main" by default.
    return device_.CreateShader(stage, format_, bytes,
                                format_ == ShaderFormat::SPIRV ? "main" : entry, resources);
}

} // namespace slop
