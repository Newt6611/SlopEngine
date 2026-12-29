#pragma once

#include "engine/assets/animation_clip.h"
#include "engine/assets/particle_definition_2d.h"
#include "engine/components/particle_emitter_2d.h"
#include "engine/components/scene_2d.h"
#include "engine/components/transform.h"
#include "engine/serialization/prefab.h"
#include <optional>

#include <filesystem>
#include <string>
#include <variant>
#include <vector>

namespace slop {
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
};

struct SceneDefinition {
    std::string Name;
    std::vector<SceneNode> Entities;
};

struct ProjectDefinition {
    std::string Name;
    std::filesystem::path Module;
    std::filesystem::path Assets;
};

using SlopFile = std::variant<ParticleDefinition2D, SceneDefinition, AnimationClip,
                              ProjectDefinition, PrefabOverrides>;

// Tools can request the resolved preview path without adding it to runtime clips.
[[nodiscard]] SlopFile LoadSlopFile(const std::filesystem::path& path,
                                    std::filesystem::path* preview_sprite = nullptr,
                                    const SceneRegistry* types = nullptr);
void ReloadParticleAsset(ParticleEmitter2D& emitter);
void SaveScene(const std::filesystem::path& path, const SceneDefinition& scene,
               const SceneRegistry& types = ComponentRegistry());
} // namespace slop
