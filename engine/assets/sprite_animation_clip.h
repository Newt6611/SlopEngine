#pragma once

#include "engine/assets/sprite.h"

#include <vector>

namespace slop {

// The sprites must outlive the clip. Playback state belongs to each animator.
struct SpriteAnimationClip {
    struct Frame {
        const slop::Sprite& Sprite;
        double Duration; // Seconds
    };

    explicit SpriteAnimationClip(std::vector<Frame> frames, bool loop = false);

    const std::vector<Frame> Frames;
    const bool Loop;
};

} // namespace slop
