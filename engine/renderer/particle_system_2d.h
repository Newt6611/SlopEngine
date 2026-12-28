#pragma once

#include "engine/assets/sprite.h"

#include <functional>
#include <glm/vec4.hpp>
#include <vector>

namespace slop {
class Canvas2D;
struct ParticleDefinition2D;

struct ParticleFrame2D {
    glm::vec2 Position{};
    glm::vec2 Size{};
    glm::vec4 Color{1.f};
    slop::Sprite Sprite{};
};

// One sampler per burst. Return an empty frame to hide an individual particle.
class ParticleSystem2D {
public:
    using Sampler = std::function<ParticleFrame2D(int index, float age)>;

    // Start, duration and playback time share a clock. The sampler receives age in [0, 1).
    void Emit(int count, float start, float duration, Sampler sample);
    // Sample one ray at normalized age [0, 1) without advancing playback.
    static ParticleFrame2D Sample(const ParticleDefinition2D& p, glm::vec2 origin, int i, float age);
    // Emit one cycle at a canvas position. The playback owner controls looping.
    void Emit(const ParticleDefinition2D& definition, glm::vec2 origin, float start);
    // Advance monotonically, or repeat a time while paused. Clear before restarting the clock.
    void Draw(Canvas2D& canvas, float playback_time);
    void Clear() { bursts_.clear(); }

private:
    struct Burst {
        int Count;
        float Start;
        float Duration;
        Sampler Sample;
    };
    std::vector<Burst> bursts_;
};
} // namespace slop
