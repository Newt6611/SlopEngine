#pragma once

#include "engine/assets/particle_definition_2d.h"

#include <filesystem>

namespace slop {

// Read and write version 1 particle2d .slop files. Failures throw std::runtime_error.
[[nodiscard]] ParticleDefinition2D LoadParticle2D(const std::filesystem::path& path);
void SaveParticle2D(const std::filesystem::path& path, const ParticleDefinition2D& particle);

} // namespace slop
