#pragma once

#include "engine/assets/sprite_animation_library.h"

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <string_view>

namespace slop {

class SpriteAnimator final {
public:
    // The library must outlive this component.
    explicit SpriteAnimator(const SpriteAnimationLibrary& library);
    SpriteAnimator(SpriteAnimationLibrary&&) = delete;

    void Play(std::string_view name);
    void Pause();
    void Resume();
    void Stop();
    void SetSpeed(float speed);
    [[nodiscard]] bool IsPlaying() const { return state_ == State::PLAYING; }
    [[nodiscard]] std::size_t GetCurrentFrame() const { return frame_; }

    // Register one handler per named frame or completion. An empty callback clears it.
    using Callback = std::function<void()>;
    void OnFrame(std::string_view name, std::size_t index, Callback callback);
    void OnComplete(std::string_view name, Callback callback);

private:
    friend class SpriteAnimationSystem;
    enum class State { STOPPED, PLAYING, PAUSED };

    const SpriteAnimationLibrary* library_;
    const SpriteAnimationLibrary::Entry* current_ = nullptr;
    State state_ = State::STOPPED;
    std::size_t frame_ = 0;
    double elapsed_ = 0.0;
    float speed_ = 1.0f;
    bool first_frame_pending_ = false;

    // Queued callbacks keep their captured state even if a handler removes the animator.
    struct Handlers {
        std::map<std::size_t, std::shared_ptr<Callback>> Frames;
        std::shared_ptr<Callback> Complete;
    };
    std::map<const SpriteAnimationLibrary::Entry*, Handlers> handlers_;
};

} // namespace slop
