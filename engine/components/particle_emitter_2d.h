#pragma once

#include "engine/assets/particle_definition_2d.h"

#include <filesystem>

namespace slop {
struct ParticleEmitter2D {
    ParticleDefinition2D Particle{.Name = "Firework", .Loop = true};
    // Empty for inline settings. Linked assets use absolute paths in memory.
    std::filesystem::path AssetPath{};
    std::string LoadError{};
};
} // namespace slop
