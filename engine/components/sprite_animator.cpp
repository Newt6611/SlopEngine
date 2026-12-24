#include "engine/components/sprite_animator.h"

#include "engine/assets/sprite_animation_clip.h"
#include "engine/core/logger.h"

#include <cmath>
#include <utility>

namespace slop {

SpriteAnimator::SpriteAnimator(const SpriteAnimationLibrary& library) : library_(&library) {}

void SpriteAnimator::Play(std::string_view name) {
    current_ = &library_->GetEntry(name);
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

void SpriteAnimator::OnFrame(std::string_view name, std::size_t index, Callback callback) {
    const auto& entry = library_->GetEntry(name);
    if (index >= entry.Clip.Frames.size()) {
        log::Fatal("Frame index {} is out of range for animation '{}'", index, name);
    }
    auto& frames = handlers_[&entry].Frames;
    if (callback) {
        frames[index] = std::make_shared<Callback>(std::move(callback));
    } else {
        frames.erase(index);
    }
}

void SpriteAnimator::OnComplete(std::string_view name, Callback callback) {
    const auto& entry = library_->GetEntry(name);
    handlers_[&entry].Complete =
        callback ? std::make_shared<Callback>(std::move(callback)) : nullptr;
}

} // namespace slop
