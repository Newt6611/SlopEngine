#pragma once

#include "engine/app/game_module.h"
#include "engine/assets/scene.h"

namespace slop {
class AssetManager;

// Start once per host world. The host supplies InputState and updates Viewport3D::Size
// before each frame. Assets must outlive the world.
[[nodiscard]] SceneInstance
StartScene3D(flecs::world& world, const SceneDefinition& scene, AssetManager& assets,
             GameModule game = {}, const std::filesystem::path& directory = {},
             const std::map<std::string, PrefabOverrides>& overrides = {});
} // namespace slop
