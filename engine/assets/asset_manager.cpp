#include "engine/assets/asset_manager.h"

#include "engine/assets/shader_compiler.h"
#include "engine/core/logger.h"
#include "engine/renderer/gltf.h"
#include "engine/renderer/upload_batch.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_filesystem.h>

#include <utility>

namespace slop {

AssetManager::AssetManager(Device& device) : device_(device) {
    const char* base = SDL_GetBasePath();
    if (!base) {
        log::Fatal("Cannot locate assets: {}", SDL_GetError());
    }
    base_path_ = base;
}

AssetManager::~AssetManager() = default;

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
