#include "engine/assets/asset_manager.h"

#include "engine/core/logger.h"
#include "engine/renderer/gltf.h"
#include "engine/renderer/upload_batch.h"
#include "engine/rhi/device.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_iostream.h>

#include <span>
#include <utility>

namespace slop {

AssetManager::AssetManager(Device& device) : device_(device) {
    const char* base = SDL_GetBasePath();
    if (!base) {
        log::Fatal("Cannot locate assets: {}", SDL_GetError());
    }
    base_path_ = base;
}

const Model& AssetManager::LoadModel(const std::filesystem::path& path) {
    const auto key = (base_path_ / path).lexically_normal();
    if (auto it = models_.find(key); it != models_.end()) {
        return it->second;
    }

    auto data = LoadGltfModel(key.string());
    auto& model = models_.try_emplace(key, device_, data).first->second;
    pending_.push_back({model, std::move(data)});
    return model;
}

void AssetManager::UploadPending() {
    if (pending_.empty()) {
        return;
    }

    UploadBatch batch;
    for (const auto& upload : pending_) {
        upload.Destination.QueueUpload(batch, upload.Data);
    }
    batch.Submit(device_);
    pending_.clear();
}

const Shader& AssetManager::LoadShader(const std::string& name, ShaderStage stage,
                                       ShaderResources resources) {
    ShaderKey key{name, stage, resources.UniformBuffers, resources.Samplers};
    if (auto it = shaders_.find(key); it != shaders_.end()) {
        return *it->second;
    }

    ShaderFormat format;
    const char* extension;
    if (device_.SupportsShaderFormat(ShaderFormat::MSL)) {
        format = ShaderFormat::MSL;
        extension = "msl";
    } else if (device_.SupportsShaderFormat(ShaderFormat::DXIL)) {
        format = ShaderFormat::DXIL;
        extension = "dxil";
    } else if (device_.SupportsShaderFormat(ShaderFormat::SPIRV)) {
        format = ShaderFormat::SPIRV;
        extension = "spv";
    } else {
        log::Fatal("No supported shader format for {}", name);
    }

    const bool vertex = stage == ShaderStage::VERTEX;
    const auto filename = name + (vertex ? ".vert." : ".frag.") + extension;
    const auto path = (base_path_ / "shaders" / filename).string();
    std::size_t size = 0;
    std::unique_ptr<void, decltype(&SDL_free)> file(SDL_LoadFile(path.c_str(), &size), SDL_free);
    if (!file) {
        log::Fatal("Cannot load {}: {}", path, SDL_GetError());
    }

    const std::span code(static_cast<const std::uint8_t*>(file.get()), size);
    auto shader = device_.CreateShader(stage, format, code, vertex ? "VertexMain" : "FragmentMain",
                                       resources);
    if (!shader) {
        log::Fatal("Cannot create shader from {}", path);
    }
    return *shaders_.emplace(std::move(key), std::move(shader)).first->second;
}

} // namespace slop
