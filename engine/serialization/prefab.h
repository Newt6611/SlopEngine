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
    const char* (*LegacyChild)(std::string_view component) = nullptr;
};

using ComponentOverrides = std::map<std::string, std::optional<SceneFields>, std::less<>>;

struct PrefabNode {
    std::string Path;
    flecs::entity Entity;
    SceneComponents Defaults;
};
using PrefabNodes = std::vector<PrefabNode>;
PrefabNodes CapturePrefabNodes(flecs::entity root, const SceneRegistry& types);

struct PrefabOverrides {
    std::string Name;
    ComponentOverrides Components;
    std::map<std::string, ComponentOverrides, std::less<>> Children{};
};

// The returned nodes own independent component values in the caller's world.
// Their defaults snapshot the resolved prefab, before per-instance overrides.
PrefabNodes InstantiatePrefab(flecs::entity prefab, const PrefabOverrides& changes,
                              const SceneRegistry& types, const PrefabOverrides* asset = nullptr);
void RegisterPrefabComponents(flecs::world& world);
std::vector<flecs::entity> RegisteredPrefabs(const flecs::world& world);
void ApplyPrefabOverrides(flecs::entity prefab, const PrefabOverrides& changes,
                          const SceneRegistry& types);
std::optional<PrefabOverrides> ReadPrefabOverrides(flecs::entity prefab,
                                                   const std::filesystem::path& assets,
                                                   const SceneRegistry& types);
void LoadPrefabOverrides(flecs::entity prefab, const std::filesystem::path& assets,
                         const SceneRegistry& types);
PrefabOverrides CapturePrefabOverrides(const PrefabNodes& nodes, const SceneRegistry& types);
void SavePrefabOverrides(const std::filesystem::path& path, const PrefabOverrides& changes);
} // namespace slop
