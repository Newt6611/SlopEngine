#include "engine/assets/sprite_animation_clip.h"

#include "engine/core/logger.h"

#include <cmath>
#include <utility>

namespace slop {

SpriteAnimationClip::SpriteAnimationClip(std::vector<Frame> frames, bool loop)
    : Frames(std::move(frames)), Loop(loop) {
    if (Frames.empty()) {
        log::Fatal("A sprite animation needs at least one frame");
    }
    for (const auto& frame : Frames) {
        if (!std::isfinite(frame.Duration) || frame.Duration <= 0.0) {
            log::Fatal("Frame duration must be finite and positive");
        }
    }
}

} // namespace slop
