#pragma once

#include "engine/components/particle_emitter_2d.h"
#include "engine/components/scene_2d.h"
#include "engine/components/transform.h"
#include "engine/serialization/prefab.h"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace slop {
// Scene-local IDs remain stable across loads. Display names need not be unique.
struct SceneIdentity {
    std::string Id, Name;
    bool Visible = true;
};

// Hidden groups retain their layout and transforms so they can be shown immediately.
[[nodiscard]] bool IsSceneVisible(flecs::entity entity);

struct SceneNode {
    std::string Id;
    std::string Name;
    std::string Parent;
    Transform Local;
    std::optional<ParticleEmitter2D> Emitter{};
    std::optional<Sprite2D> Sprite{};
    std::optional<Camera2D> Camera{};
    SceneComponents Components{};
    std::optional<PrefabOverrides> Prefab{};
    bool Visible = true;
};

// The world owns the entities. This result only borrows handles.
struct SceneInstance {
    std::vector<flecs::entity> Entities;
    std::map<flecs::entity_t, PrefabNodes> Prefabs;

    [[nodiscard]] flecs::entity Find(std::string_view id) const;
};

struct SceneDefinition {
    std::string Name;
    std::vector<SceneNode> Entities;
    // Runtime prefabs are already prepared in the world. The editor can preview
    // saved overrides without modifying the registered C++ defaults.
    SceneInstance Instantiate(flecs::world& world,
                              const std::map<std::string, PrefabOverrides>& overrides = {}) const;
};
} // namespace slop
