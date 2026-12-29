#include "engine/assets/asset_manager.h"

#include "engine/assets/shader_compiler.h"
#include "engine/core/logger.h"
#include "engine/renderer/gltf.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"
#include "engine/serialization/particle_serializer.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>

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

AssetManager::~AssetManager() = default;

const ParticleDefinition2D& AssetManager::LoadParticle(const std::filesystem::path& path) {
    const auto& root = source_root_.empty() ? base_path_ : source_root_;
    const auto key = (root / path).lexically_normal();
    if (auto it = particles_.find(key); it != particles_.end())
        return it->second.Definition;

    ParticleAsset asset;
    if (!source_root_.empty())
        RefreshParticle(key, asset);
    // A valid particle definition always has a name. Fall back to the packaged copy on startup.
    if (asset.Definition.Name.empty())
        asset.Definition = LoadParticle2D(base_path_ / path);
    return particles_.emplace(key, std::move(asset)).first->second.Definition;
}

void AssetManager::RefreshParticle(const std::filesystem::path& source, ParticleAsset& asset) {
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
        asset.Definition = LoadParticle2D(source);
    } catch (const std::runtime_error& e) {
        log::Warn("Cannot reload particle '{}': {}", source.string(), e.what());
    }
}

void AssetManager::PollChanges(float delta_time) {
    if (source_root_.empty() || particles_.empty())
        return;
    poll_delay_ -= delta_time;
    if (poll_delay_ > 0)
        return;
    poll_delay_ = .25f;
    for (auto& [key, asset] : particles_)
        RefreshParticle(key, asset);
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
    ShaderKey key{name, stage, resources.UniformBuffers, resources.Samplers};
    if (auto it = shaders_.find(key); it != shaders_.end()) {
        return *it->second;
    }

    if (!compiler_) {
        compiler_ = std::make_unique<ShaderCompiler>(device_);
    }
    const auto path = base_path_ / "shaders" / (name + ".slang");
    auto shader = compiler_->Compile(path, stage, resources);
    if (!shader) {
        log::Fatal("Cannot create shader from {}", path.string());
    }
    return *shaders_.emplace(std::move(key), std::move(shader)).first->second;
}

} // namespace slop
