#pragma once

#include "engine/assets/font.h"
#include "engine/assets/sprite.h"
#include "engine/renderer/model.h"
#include "engine/rhi/shader.h"

#include <compare>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace slop {

class Device;
class ShaderCompiler;

struct TextureOptions {
    bool GenerateMipmaps = false;
};

class AssetManager final {
public:
    explicit AssetManager(Device& device);
    ~AssetManager();

    [[nodiscard]] const std::filesystem::path& GetBasePath() const { return base_path_; }

    // Relative paths start beside the executable. Models live as long as this manager.
    [[nodiscard]] const Model& LoadModel(const std::filesystem::path& path);
    // Color textures use sRGB. The manager owns the returned texture.
    [[nodiscard]] const Texture& LoadTexture(const std::filesystem::path& path,
                                             TextureOptions options = {});
    // The full-image sprite shares its texture with LoadTexture().
    [[nodiscard]] const Sprite& LoadSprite(const std::filesystem::path& path,
                                           TextureOptions options = {});
    [[nodiscard]] Font& LoadFont(const std::filesystem::path& path, int pixel_height,
                                 FontOptions options = {});
    // Call after preparing text and before rendering any new assets or glyphs.
    void UploadPending();

    // Shaders are ready immediately and stay cached for this device.
    [[nodiscard]] const Shader& LoadShader(const std::string& name, ShaderStage stage,
                                           ShaderResources resources = {});

private:
    struct PendingModel {
        const Model& Destination;
        ModelData Data;
    };

    struct PendingTexture {
        const Texture& Destination;
        Image Data;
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
    std::map<std::pair<std::filesystem::path, bool>, std::unique_ptr<Texture>> textures_;
    std::unordered_map<const Texture*, Sprite> sprites_;
    std::map<std::tuple<std::filesystem::path, int, FontOptions>, Font> fonts_;
    std::vector<PendingModel> pending_models_;
    std::vector<PendingTexture> pending_textures_;
    std::unique_ptr<ShaderCompiler> compiler_;
    std::map<ShaderKey, std::unique_ptr<Shader>> shaders_;
};

} // namespace slop
