#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <memory>

namespace slop {

struct SpriteAnimationClip;

class SpriteAnimator final {
public:
    // The clip must outlive this component.
    explicit SpriteAnimator(const SpriteAnimationClip& clip);
    SpriteAnimator(SpriteAnimationClip&&) = delete;

    void Play();
    void Pause();
    void Resume();
    void Stop();
    void SetSpeed(float speed);
    [[nodiscard]] bool IsPlaying() const { return state_ == State::PLAYING; }
    [[nodiscard]] std::size_t GetCurrentFrame() const { return frame_; }

    // Register one handler per frame index or completion. An empty callback clears it.
    using Callback = std::function<void()>;
    void OnFrame(std::size_t index, Callback callback);
    void OnComplete(Callback callback);

private:
    friend class SpriteAnimationSystem;
    enum class State { STOPPED, PLAYING, PAUSED };

    const SpriteAnimationClip* clip_;
    State state_ = State::STOPPED;
    std::size_t frame_ = 0;
    double elapsed_ = 0.0;
    float speed_ = 1.0f;
    bool first_frame_pending_ = false;

    // Queued callbacks keep their captured state even if a handler removes the animator.
    std::map<std::size_t, std::shared_ptr<Callback>> frame_callbacks_;
    std::shared_ptr<Callback> on_complete_;
};

} // namespace slop
