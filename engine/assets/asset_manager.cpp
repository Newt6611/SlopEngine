#include "engine/assets/asset_manager.h"

#include "engine/assets/shader_compiler.h"
#include "engine/core/logger.h"
#include "engine/renderer/gltf.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/serialization/animation_serializer.h"
#include "engine/serialization/particle_serializer.h"
#include "engine/serialization/slop_file.h"

#include <stdexcept>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>

#include <type_traits>
#include <utility>

namespace slop {

AssetManager::AssetManager(Device& device, std::filesystem::path source_root)
    : device_(device), source_root_(std::move(source_root)) {
    const char* base = SDL_GetBasePath();
    if (!base) {
        log::Fatal("Cannot locate assets: {}", SDL_GetError());
    }
    base_path_ = base;
}

AssetManager::AssetManager(Device& device, const ProjectDefinition& project, bool hot_reload)
    : device_(device), base_path_(project.Assets) {
    if (hot_reload)
        source_root_ = base_path_;
}

AssetManager::~AssetManager() = default;

void AssetManager::Preload(const ProjectDefinition& project, const SceneRegistry& types) {
    for (const auto& [key, path] : project.AudioCues) {
        if (audio_cues_.contains(key))
            continue;
        auto file = LoadSlopFile(project.Assets / path);
        auto* cue = std::get_if<AudioCue>(&file);
        if (!cue)
            throw std::runtime_error("Expected audio cue: " + path.string());
        if (!project.Sounds.contains(cue->Clip))
            throw std::runtime_error(path.string() + ": unknown audio clip: " + cue->Clip);
        audio_cues_.emplace(key, std::move(*cue));
    }
    for (const auto& [key, path] : project.Animations) {
        const auto& clip = LoadAnimationClip(path);
        for (const auto& event : clip.Events) {
            if (event.Type == "PlayAudioCue" || event.Type == "slop::PlayAudioCue") {
                const auto& cue = event.Data.at("Cue");
                if (!audio_cues_.contains(cue))
                    throw std::runtime_error(path.string() + ": unknown audio cue: " + cue);
            }
        }
    }
    for (const auto& [key, path] : project.Particles)
        (void)LoadParticle(path);
    for (const auto& [key, path] : project.Textures) {
        (void)LoadSprite(path);
        texture_paths_.emplace(key, path);
    }
    for (const auto& [key, path] : project.Scenes)
        if (!scenes_.contains(key))
            scenes_.emplace(key, LoadScene(path, types));
}

const AudioCue& AssetManager::GetAudioCue(const std::filesystem::path& path) const {
    auto it = audio_cues_.find(path.lexically_normal().generic_string());
    if (it == audio_cues_.end())
        throw std::runtime_error("Audio cue was not preloaded: " + path.string());
    return it->second;
}

const SceneDefinition& AssetManager::GetScene(const std::filesystem::path& path) const {
    auto it = scenes_.find(path.lexically_normal().generic_string());
    if (it == scenes_.end())
        throw std::runtime_error("Scene was not preloaded: " + path.string());
    return it->second;
}

SceneDefinition AssetManager::LoadScene(const std::filesystem::path& path,
                                        const SceneRegistry& types) const {
    auto root = source_root_.empty() ? base_path_ : source_root_;
    if (!source_root_.empty() && !std::filesystem::exists(root / path))
        root = base_path_;
    auto file = LoadSlopFile(root / path, nullptr, &types);
    auto* scene = std::get_if<SceneDefinition>(&file);
    if (!scene)
        throw std::runtime_error("Expected scene at " + path.string());
    return std::move(*scene);
}

template <class T>
const T& AssetManager::GetSource(const std::filesystem::path& path, const SourceCache<T>& cache) const {
    const auto& root = source_root_.empty() ? base_path_ : source_root_;
    auto source = (root / path).lexically_normal();
    if (source.extension() != ".slop")
        source += ".slop";
    auto it = cache.find(source);
    if (it == cache.end())
        throw std::runtime_error("Asset was not preloaded: " + path.string());
    return *it->second.Value;
}

const ParticleDefinition2D& AssetManager::GetParticle(const std::filesystem::path& path) const {
    return GetSource(path, particles_);
}

const AnimationClip& AssetManager::GetAnimationClip(const std::filesystem::path& path) const {
    return GetSource(path, animations_);
}

const ParticleDefinition2D& AssetManager::LoadParticle(const std::filesystem::path& path) {
    return LoadSource(path, particles_, LoadParticle2D);
}

const AnimationClip& AssetManager::LoadAnimationClip(const std::filesystem::path& path) {
    return LoadSource(path, animations_, slop::LoadAnimationClip);
}

template <class T>
const T& AssetManager::LoadSource(const std::filesystem::path& path, SourceCache<T>& cache,
                                  T (*load)(const std::filesystem::path&)) {
    const auto& root = source_root_.empty() ? base_path_ : source_root_;
    const auto key = (root / path).lexically_normal();
    if (auto it = cache.find(key); it != cache.end())
        return *it->second.Value;

    SourceAsset<T> asset;
    if (!source_root_.empty())
        Refresh(key, asset, load);
    if (!asset.Value)
        asset.Value.emplace(load(base_path_ / path));
    return *cache.emplace(key, std::move(asset)).first->second.Value;
}

template <class T>
void AssetManager::Refresh(const std::filesystem::path& source, SourceAsset<T>& asset,
                           T (*load)(const std::filesystem::path&)) {
    std::error_code error;
    const auto modified = std::filesystem::last_write_time(source, error);
    if (error) {
        // A save may briefly remove the file before replacing it.
        asset.Modified.reset();
        return;
    }
    if (asset.Modified == modified)
        return;

    asset.Modified = modified;
    try {
        // Parse before replacing the cached object, keeping its address stable for clients.
        auto next = load(source);
        if constexpr (std::is_same_v<T, AnimationClip>) {
            if (asset.Value)
                next.revision_ = asset.Value->GetRevision() + 1;
        }
        asset.Value.emplace(std::move(next));
    } catch (const std::runtime_error& e) {
        log::Warn("Cannot reload asset '{}': {}", source.string(), e.what());
    }
}

void AssetManager::PollChanges(float delta_time) {
    if (source_root_.empty() || (particles_.empty() && animations_.empty()))
        return;
    poll_delay_ -= delta_time;
    if (poll_delay_ > 0)
        return;
    poll_delay_ = .25f;
    for (auto& [key, asset] : particles_)
        Refresh(key, asset, LoadParticle2D);
    for (auto& [key, asset] : animations_)
        Refresh(key, asset, slop::LoadAnimationClip);
}

const Model& AssetManager::LoadModel(const std::filesystem::path& path) {
    const auto key = (base_path_ / path).lexically_normal();
    if (auto it = models_.find(key); it != models_.end()) {
        return it->second;
    }

    auto data = LoadGltfModel(key.string());
    auto& model = models_.try_emplace(key, device_, data).first->second;
    pending_models_.push_back({model, std::move(data)});
    return model;
}

const Texture& AssetManager::GetTexture(const std::filesystem::path& path,
                                        TextureOptions options) const {
    const auto relative = path.lexically_normal();
    const auto found = texture_paths_.find(relative);
    const auto key = (base_path_ / (found == texture_paths_.end() ? relative : found->second)).lexically_normal();
    auto it = textures_.find({key, options.GenerateMipmaps});
    if (it == textures_.end())
        throw std::runtime_error("Texture was not preloaded: " + path.string());
    return *it->second;
}

const Sprite& AssetManager::GetSprite(const std::filesystem::path& path, TextureOptions options) const {
    return sprites_.at(&GetTexture(path, options));
}

const Texture& AssetManager::LoadTexture(const std::filesystem::path& path,
                                         TextureOptions options) {
    const auto key = (base_path_ / path).lexically_normal();
    const auto variant = std::pair{key, options.GenerateMipmaps};
    if (auto it = textures_.find(variant); it != textures_.end()) {
        return *it->second;
    }

    auto image = LoadImage(key.string());
    auto texture = device_.CreateTexture({
        .Width = image.Width,
        .Height = image.Height,
        .Format = TextureFormat::RGBA8_SRGB,
        .Usage = TextureUsageFlags::SAMPLED,
        .GenerateMipmaps = options.GenerateMipmaps,
    });
    auto& cached = *textures_.emplace(variant, std::move(texture)).first->second;
    pending_textures_.push_back({cached, std::move(image)});
    return cached;
}

const Sprite& AssetManager::LoadSprite(const std::filesystem::path& path, TextureOptions options) {
    const auto& texture = LoadTexture(path, options);
    return sprites_.try_emplace(&texture, texture).first->second;
}

Font& AssetManager::LoadFont(const std::filesystem::path& path, int pixel_height,
                             FontOptions options) {
    const auto file = (base_path_ / path).lexically_normal();
    return fonts_
        .try_emplace(std::tuple{file, pixel_height, options}, device_, file, pixel_height, options)
        .first->second;
}

void AssetManager::UploadPending() {
    UploadBatch batch;
    for (auto& [key, font] : fonts_) {
        font.QueueUpload(batch);
    }
    for (const auto& upload : pending_models_) {
        upload.Destination.QueueUpload(batch, upload.Data);
    }
    for (const auto& upload : pending_textures_) {
        batch.Add(upload.Data.Pixels, upload.Destination);
    }
    batch.Submit(device_);
    pending_models_.clear();
    pending_textures_.clear();
}

const Shader& AssetManager::LoadShader(const std::string& name, ShaderStage stage,
                                       ShaderResources resources) {
    ShaderKey key{name, stage, resources.UniformBuffers, resources.Samplers, resources.Textures};
    if (auto it = shaders_.find(key); it != shaders_.end()) {
        return *it->second;
    }

    if (!compiler_) {
        compiler_ = std::make_unique<ShaderCompiler>(device_);
    }
    const auto relative = std::filesystem::path("shaders") / (name + ".slang");
    auto path = base_path_ / relative;
    // slop_configure_game installs shared engine shaders beside the executable.
    if (!std::filesystem::exists(path)) {
        if (const auto* base = SDL_GetBasePath())
            path = base / relative;
    }
    auto shader = compiler_->Compile(path, stage, resources);
    if (!shader) {
        log::Fatal("Cannot create shader from {}", path.string());
    }
    return *shaders_.emplace(std::move(key), std::move(shader)).first->second;
}

} // namespace slop
