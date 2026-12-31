#pragma once

#include "engine/app/game_module.h"
#include "engine/assets/scene.h"

namespace slop {
class AssetManager;
class Model;

struct ModelNode {
    std::size_t Index;
    std::string Name;
};

struct ModelNodes {
    // Selected scene only, in depth-first order. Names need not be unique.
    std::vector<flecs::entity> Entities;
    [[nodiscard]] flecs::entity Find(std::string_view name) const;
};

// Call during setup, outside deferred systems. The model must outlive its entities.
// Keeps the root's Model3D metadata but replaces whole-model rendering with child meshes.
void ExpandModel3D(flecs::entity root, const Model& model);

// Start once per host world. The host supplies InputState and updates Viewport3D::Size
// before each frame. Assets must outlive the world.
[[nodiscard]] SceneInstance
StartScene3D(flecs::world& world, const SceneDefinition& scene, AssetManager& assets,
             GameModule game = {}, const std::filesystem::path& directory = {},
             const std::map<std::string, PrefabOverrides>& overrides = {});
} // namespace slop
