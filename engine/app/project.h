#pragma once

#include "engine/window/window.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace slop {

struct ProjectDefinition {
    std::string Name;
    std::filesystem::path Module;
    std::filesystem::path Assets;
    std::optional<std::string> StartupScene;
    // Keys omit the extension and keep every directory below Assets.
    using AssetPaths = std::map<std::string, std::filesystem::path>;
    AssetPaths Scenes;
    AssetPaths Animations;
    AssetPaths Particles;
    AssetPaths Textures;
    AssetPaths Sounds;
    AssetPaths AudioCues;
    void IndexAssets();
    WindowConfig Window{.Title = {}, .Width = 1280, .Height = 720, .Resizable = true};
};

// Resolves paths relative to the manifest. Only the editor loads the native module.
[[nodiscard]] ProjectDefinition LoadProject(const std::filesystem::path& path);

} // namespace slop
