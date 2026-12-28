#pragma once

#include "engine/assets/particle_definition_2d.h"
#include "engine/components/transform.h"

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
};

struct SceneDefinition {
    std::string Name;
    std::vector<SceneNode> Entities;
};

using SlopFile = std::variant<ParticleDefinition2D, SceneDefinition>;

[[nodiscard]] SlopFile LoadSlopFile(const std::filesystem::path& path);
void SaveScene(const std::filesystem::path& path, const SceneDefinition& scene);
} // namespace slop
