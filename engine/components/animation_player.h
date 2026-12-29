#pragma once

#include "engine/assets/animation_library.h"

#include <flecs.h>

#include <cstddef>
#include <vector>

namespace slop {

class AnimationPlayer final {
public:
    // The library must outlive this component.
    explicit AnimationPlayer(const AnimationLibrary& library) : library_(&library) {}
    AnimationPlayer(AnimationLibrary&&) = delete;

    void Play(std::string_view name, bool loop = false);
    void Pause();
    void Resume();
    void Stop();
    void SetSpeed(float speed);
    void Seek(double seconds);
    void Advance(double delta_seconds);

    [[nodiscard]] bool IsPlaying() const { return state_ == State::PLAYING; }
    [[nodiscard]] double GetTime() const { return time_; }
    [[nodiscard]] const AnimationClip* GetCurrentClip() const { return current_; }

private:
    friend class AnimationSystem;

    struct Binding {
        flecs::entity_t Target;
        flecs::entity_t Component;
        std::size_t Offset;
    };

    enum class State { STOPPED, PLAYING, PAUSED };

    const AnimationLibrary* library_;
    const AnimationClip* current_ = nullptr;
    State state_ = State::STOPPED;
    std::size_t revision_ = 0;
    double time_ = 0.0;
    float speed_ = 1.0f;
    bool loop_ = false;
    bool dirty_ = false;
    flecs::entity_t bound_root_ = 0;
    std::vector<Binding> bindings_;
};

} // namespace slop
