#include "engine/components/sprite_animator.h"

#include "engine/assets/sprite_animation_clip.h"
#include "engine/core/logger.h"

#include <cmath>
#include <utility>

namespace slop {

SpriteAnimator::SpriteAnimator(const SpriteAnimationClip& clip) : clip_(&clip) {}

void SpriteAnimator::Play() {
    Stop();
    state_ = State::PLAYING;
    first_frame_pending_ = true;
}

void SpriteAnimator::Pause() {
    if (IsPlaying()) {
        state_ = State::PAUSED;
    }
}

void SpriteAnimator::Resume() {
    if (state_ == State::PAUSED) {
        state_ = State::PLAYING;
    }
}

void SpriteAnimator::Stop() {
    state_ = State::STOPPED;
    frame_ = 0;
    elapsed_ = 0.0;
    first_frame_pending_ = false;
}

void SpriteAnimator::SetSpeed(float speed) {
    if (!std::isfinite(speed) || speed <= 0.0f) {
        log::Fatal("Playback speed must be finite and positive");
    }
    speed_ = speed;
}

void SpriteAnimator::OnFrame(std::size_t index, Callback callback) {
    if (index >= clip_->Frames.size()) {
        log::Fatal("Animation frame index {} is out of range", index);
    }
    if (callback) {
        frame_callbacks_[index] = std::make_shared<Callback>(std::move(callback));
    } else {
        frame_callbacks_.erase(index);
    }
}

void SpriteAnimator::OnComplete(Callback callback) {
    on_complete_ = callback ? std::make_shared<Callback>(std::move(callback)) : nullptr;
}

} // namespace slop
