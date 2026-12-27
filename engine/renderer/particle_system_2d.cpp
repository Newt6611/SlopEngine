#include "particle_system_2d.h"

#include "engine/renderer/canvas_2d.h"

#include <stdexcept>
#include <utility>

namespace slop {
void ParticleSystem2D::Emit(int count, float start, float duration, Sampler sample) {
    if (count < 0 || !(duration > 0) || !sample)
        throw std::invalid_argument("Invalid particle count, duration or sampler");
    if (count)
        bursts_.push_back({count, start, duration, std::move(sample)});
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
