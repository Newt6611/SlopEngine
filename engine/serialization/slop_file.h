#pragma once

#include "engine/assets/animation_clip.h"
#include "engine/assets/particle_definition_2d.h"
#include "engine/assets/scene.h"

#include <filesystem>
#include <string>
#include <variant>

namespace slop {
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
