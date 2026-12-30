#pragma once

#include "engine/assets/animation_clip.h"
#include "engine/assets/audio_cue.h"
#include "engine/assets/font.h"
#include "engine/assets/particle_definition_2d.h"
#include "engine/assets/scene.h"
#include "engine/assets/sprite.h"
#include "engine/renderer/model.h"
#include "engine/rhi/shader.h"

#include <compare>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace slop {

class Device;
struct ProjectDefinition;
class ShaderCompiler;

struct TextureOptions {
    bool GenerateMipmaps = false;
};

class AssetManager final {
public:
    // An optional source root enables hot reload for editable assets during development.
    explicit AssetManager(Device& device, std::filesystem::path source_root = {});
    AssetManager(Device& device, const ProjectDefinition& project, bool hot_reload);
    ~AssetManager();

    [[nodiscard]] const std::filesystem::path& GetBasePath() const { return base_path_; }

    void Preload(const ProjectDefinition& project, const SceneRegistry& types = ComponentRegistry());
    // Getters only access memory and throw if an asset was not preloaded.
    [[nodiscard]] const AudioCue& GetAudioCue(const std::filesystem::path& path) const;
    [[nodiscard]] const ParticleDefinition2D& GetParticle(const std::filesystem::path& path) const;
    [[nodiscard]] const AnimationClip& GetAnimationClip(const std::filesystem::path& path) const;
    [[nodiscard]] const Texture& GetTexture(const std::filesystem::path& path,
                                            TextureOptions options = {}) const;
    [[nodiscard]] const Sprite& GetSprite(const std::filesystem::path& path,
                                          TextureOptions options = {}) const;
    [[nodiscard]] const SceneDefinition& GetScene(const std::filesystem::path& path) const;

    // Pass the project registry for scenes with game-defined fields.
    [[nodiscard]] SceneDefinition LoadScene(const std::filesystem::path& path,
                                            const SceneRegistry& types = ComponentRegistry()) const;

    // Relative paths start at the project asset directory or beside the executable. Models live as long as this manager.
    [[nodiscard]] const Model& LoadModel(const std::filesystem::path& path);
    // The returned definition stays at the same address across reloads.
    [[nodiscard]] const ParticleDefinition2D& LoadParticle(const std::filesystem::path& path);
    [[nodiscard]] const AnimationClip& LoadAnimationClip(const std::filesystem::path& path);
    void PollChanges(float delta_time);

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
    template <class T> struct SourceAsset {
        std::optional<T> Value;
        std::optional<std::filesystem::file_time_type> Modified;
    };
    template <class T> using SourceCache = std::unordered_map<std::filesystem::path, SourceAsset<T>>;

    template <class T>
    const T& GetSource(const std::filesystem::path& path, const SourceCache<T>& cache) const;
    template <class T>
    const T& LoadSource(const std::filesystem::path& path, SourceCache<T>& cache,
                        T (*load)(const std::filesystem::path&));
    template <class T>
    static void Refresh(const std::filesystem::path& source, SourceAsset<T>& asset,
                        T (*load)(const std::filesystem::path&));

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
        std::uint32_t Textures;

        auto operator<=>(const ShaderKey&) const = default;
    };

    Device& device_;
    std::filesystem::path base_path_;
    std::filesystem::path source_root_;
    float poll_delay_ = 0;
    std::map<std::string, SceneDefinition> scenes_;
    std::map<std::string, AudioCue> audio_cues_;
    std::map<std::filesystem::path, std::filesystem::path> texture_paths_;
    SourceCache<ParticleDefinition2D> particles_;
    SourceCache<AnimationClip> animations_;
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
