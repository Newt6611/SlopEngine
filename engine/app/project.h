#pragma once

#include "engine/window/window.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace slop {

struct ProjectDefinition {
    std::string Name;
    std::filesystem::path Module;
    std::filesystem::path Assets;
    // Scene paths are relative to Assets, ready for AssetManager::LoadScene.
    std::map<std::string, std::filesystem::path> Scenes;
    std::optional<std::string> StartupScene;
    std::filesystem::path AnimationDirectory;
    std::filesystem::path ParticleDirectory;
    std::vector<std::filesystem::path> TextureDirectories;
    std::filesystem::path AudioDirectory;
    WindowConfig Window{.Title = {}, .Width = 1280, .Height = 720, .Resizable = true};
};

// Resolves paths relative to the manifest. Only the editor loads the native module.
[[nodiscard]] ProjectDefinition LoadProject(const std::filesystem::path& path);

} // namespace slop
