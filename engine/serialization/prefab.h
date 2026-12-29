#pragma once

#include "component_registry.h"
#include <filesystem>
#include <optional>

namespace slop {
// Project-owned metadata on the Flecs prefab, never on its instances.
struct PrefabSource {
    const char* Name;
    const char* Asset;
    bool (*Optional)(flecs::entity type) = nullptr;
    const char* (*Validate)(flecs::entity prefab) = nullptr;
};

struct PrefabOverrides {
    std::string Name;
    std::map<std::string, std::optional<SceneFields>, std::less<>> Components;
};

std::vector<flecs::entity> RegisteredPrefabs(const flecs::world& world);
void ApplyPrefabOverrides(flecs::entity prefab, const PrefabOverrides& changes,
                          const SceneRegistry& types);
void LoadPrefabOverrides(flecs::entity prefab, const std::filesystem::path& assets,
                         const SceneRegistry& types);
PrefabOverrides CapturePrefabOverrides(flecs::entity prefab, const SceneComponents& defaults,
                                       const SceneRegistry& types);
void SavePrefabOverrides(const std::filesystem::path& path, const PrefabOverrides& changes);
} // namespace slop
