#pragma once

#include "engine/renderer/model.h"
#include "engine/rhi/shader.h"

#include <compare>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace slop {

class Device;
class ShaderCompiler;

class AssetManager final {
public:
    explicit AssetManager(Device& device);
    ~AssetManager();

    // Relative paths start beside the executable. Models live as long as this manager.
    [[nodiscard]] const Model& LoadModel(const std::filesystem::path& path);
    // Call after loading and before drawing any newly loaded models.
    void UploadPending();

    // Shaders are ready immediately and stay cached for this device.
    [[nodiscard]] const Shader& LoadShader(const std::string& name, ShaderStage stage,
                                           ShaderResources resources = {});

private:
    struct PendingUpload {
        const Model& Destination;
        ModelData Data;
    };

    struct ShaderKey {
        std::string Name;
        ShaderStage Stage;
        std::uint32_t UniformBuffers;
        std::uint32_t Samplers;

        auto operator<=>(const ShaderKey&) const = default;
    };

    Device& device_;
    std::filesystem::path base_path_;
    // References to elements survive unordered_map rehashes.
    std::unordered_map<std::filesystem::path, Model> models_;
    std::vector<PendingUpload> pending_;
    std::unique_ptr<ShaderCompiler> compiler_;
    std::map<ShaderKey, std::unique_ptr<Shader>> shaders_;
};

} // namespace slop
