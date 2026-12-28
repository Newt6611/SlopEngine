#include "particle_system_2d.h"

#include "engine/assets/particle_definition_2d.h"
#include "engine/renderer/canvas_2d.h"

#include <cmath>
#include <glm/common.hpp>
#include <glm/trigonometric.hpp>

#include <stdexcept>
#include <utility>

namespace slop {
void ParticleSystem2D::Emit(int count, float start, float duration, Sampler sample) {
    if (count < 0 || !(duration > 0) || !sample)
        throw std::invalid_argument("Invalid particle count, duration or sampler");
    if (count)
        bursts_.push_back({count, start, duration, std::move(sample)});
}

void ParticleSystem2D::Emit(const ParticleDefinition2D& p, glm::vec2 origin, float start) {
    // A deterministic sample per ray keeps the burst stable during timeline scrubbing.
    Emit(p.Count, start, p.Duration,
         [p, origin](int i, float age) { return Sample(p, origin, i, age); });
}

ParticleFrame2D ParticleSystem2D::Sample(const ParticleDefinition2D& p, glm::vec2 origin, int i,
                                         float age) {
    const float angle = glm::radians(p.Angle * ((i + 0.5f) / p.Count - 0.5f));
    const glm::vec2 direction{std::sin(angle), -std::cos(angle)};
    const float speed = glm::mix(p.MinVelocity, p.MaxVelocity, glm::fract(i * 0.618034f));
    const float t = age * p.Duration;
    const float travel = p.Drag > 0 ? -std::expm1(-p.Drag * t) / p.Drag : t;
    const auto point = origin + direction * (speed * travel) + p.Gravity * (0.5f * t * t);
    const glm::vec2 size{glm::mix(p.StartSize, p.EndSize, age)};
    return ParticleFrame2D{point - size * 0.5f, size, glm::mix(p.StartColor, p.EndColor, age)};
}

void ParticleSystem2D::Draw(Canvas2D& canvas, float playback_time) {
    std::erase_if(bursts_, [playback_time](const Burst& burst) {
        return playback_time >= burst.Start + burst.Duration;
    });
    for (const auto& burst : bursts_) {
        if (playback_time < burst.Start)
            continue;
        const float age = (playback_time - burst.Start) / burst.Duration;
        for (int i = 0; i < burst.Count; ++i) {
            const auto frame = burst.Sample(i, age);
            canvas.DrawSprite(frame.Sprite, frame.Position, frame.Size, frame.Color);
        }
    }
}
} // namespace slop
