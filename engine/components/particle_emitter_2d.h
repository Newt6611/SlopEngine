#pragma once

#include "engine/assets/particle_definition_2d.h"

namespace slop {
struct ParticleEmitter2D {
    ParticleDefinition2D Particle{.Name = "Firework", .Loop = true};
};
} // namespace slop
