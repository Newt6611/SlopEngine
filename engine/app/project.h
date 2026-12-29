#pragma once

#include "engine/window/window.h"

#include <filesystem>
#include <string>

namespace slop {

struct ProjectDefinition {
    std::string Name;
    std::filesystem::path Module;
    std::filesystem::path Assets;
    WindowConfig Window{.Title = {}, .Width = 1280, .Height = 720, .Resizable = true};
};

// Resolves paths relative to the manifest. Only the editor loads the native module.
[[nodiscard]] ProjectDefinition LoadProject(const std::filesystem::path& path);

} // namespace slop
