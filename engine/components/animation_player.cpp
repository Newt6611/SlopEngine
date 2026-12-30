#include "engine/components/animation_player.h"

#include "engine/assets/animation_clip.h"
#include "engine/core/logger.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace slop {

void AnimationPlayer::Play(std::string_view name, bool loop) {
    current_ = &library_->GetClip(name);
    revision_ = current_->GetRevision();
    bindings_.clear();
    dirty_ = true;
    loop_ = loop;
    start_pending_ = true;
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
        start_pending_ = false;
        time_ = std::clamp(seconds, 0.0, current_->Duration);
    }
}

AnimationPlayer::Step AnimationPlayer::AdvanceTime(double delta_seconds) {
    if (current_ && revision_ != current_->GetRevision()) {
        // Even a same-size edit can change the target component or field offset.
        revision_ = current_->GetRevision();
        bindings_.clear();
        dirty_ = true;
        time_ = std::min(time_, current_->Duration);
    }
    if (!IsPlaying())
        return {time_, 0};
    // A zero-time update after seeking to the end must not wrap to the first marker.
    if (delta_seconds == 0.0 && !start_pending_)
        return {time_, 0};
    const double next = time_ + delta_seconds * speed_;
    if (delta_seconds < 0.0 || !std::isfinite(next)) {
        log::Fatal("Invalid animation time step");
    }

    dirty_ = true;
    // The first interval includes zero. Subsequent intervals exclude their start.
    Step step{start_pending_ ? -1.0 : time_, 0};
    start_pending_ = false;
    const double duration = current_->Duration;
    if (next < duration) {
        time_ = next;
    } else if (loop_ && duration > 0.0) {
        time_ = std::fmod(next, duration);
        if (!current_->Events.empty()) {
            // Use the same remainder as the playback cursor at fractional loop boundaries.
            const double loops = std::round((next - time_) / duration);
            if (loops >= static_cast<double>(std::numeric_limits<std::size_t>::max()))
                log::Fatal("Animation time step spans too many loops");
            step.Loops = static_cast<std::size_t>(loops);
        }
    } else {
        // Natural completion holds the final pose, while Stop rewinds.
        time_ = duration;
        state_ = State::STOPPED;
    }
    return step;
}

} // namespace slop
