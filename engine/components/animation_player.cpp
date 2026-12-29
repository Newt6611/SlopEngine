#include "engine/components/animation_player.h"

#include "engine/assets/animation_clip.h"
#include "engine/core/logger.h"

#include <algorithm>
#include <cmath>

namespace slop {

void AnimationPlayer::Play(std::string_view name, bool loop) {
    current_ = &library_->GetClip(name);
    revision_ = current_->GetRevision();
    bindings_.clear();
    dirty_ = true;
    loop_ = loop;
    time_ = 0.0;
    state_ = State::PLAYING;
}

void AnimationPlayer::Pause() {
    if (IsPlaying()) {
        state_ = State::PAUSED;
    }
}

void AnimationPlayer::Resume() {
    if (state_ == State::PAUSED) {
        state_ = State::PLAYING;
    }
}

void AnimationPlayer::Stop() {
    dirty_ = true;
    state_ = State::STOPPED;
    time_ = 0.0;
}

void AnimationPlayer::SetSpeed(float speed) {
    if (!std::isfinite(speed) || speed <= 0.0f) {
        log::Fatal("Playback speed must be finite and positive");
    }
    speed_ = speed;
}

void AnimationPlayer::Seek(double seconds) {
    if (!std::isfinite(seconds)) {
        log::Fatal("Animation time must be finite");
    }
    if (current_) {
        dirty_ = true;
        time_ = std::clamp(seconds, 0.0, current_->Duration);
    }
}

void AnimationPlayer::Advance(double delta_seconds) {
    if (current_ && revision_ != current_->GetRevision()) {
        // Even a same-size edit can change the target component or field offset.
        revision_ = current_->GetRevision();
        bindings_.clear();
        dirty_ = true;
        if (!IsPlaying())
            time_ = std::min(time_, current_->Duration);
    }
    if (!IsPlaying()) {
        return;
    }
    const double next = time_ + delta_seconds * speed_;
    if (delta_seconds < 0.0 || !std::isfinite(next)) {
        log::Fatal("Invalid animation time step");
    }

    dirty_ = true;
    const double duration = current_->Duration;
    if (next < duration) {
        time_ = next;
    } else if (loop_ && duration > 0.0) {
        time_ = std::fmod(next, duration);
    } else {
        // Natural completion holds the final pose, while Stop rewinds.
        time_ = duration;
        state_ = State::STOPPED;
    }
}

} // namespace slop
