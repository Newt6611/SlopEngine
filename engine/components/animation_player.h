#pragma once

#include "engine/assets/animation_library.h"

#include <flecs.h>

#include <cstddef>
#include <memory>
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
    // Standalone sampling has no entity. AnimationSystem also dispatches crossed events.
    void Advance(double delta_seconds) { AdvanceTime(delta_seconds); }

    [[nodiscard]] bool IsPlaying() const { return state_ == State::PLAYING; }
    [[nodiscard]] double GetTime() const { return time_; }
    [[nodiscard]] const AnimationClip* GetCurrentClip() const { return current_; }

private:
    friend class AnimationSystem;

    struct Step {
        double From;
        std::size_t Loops;
    };
    Step AdvanceTime(double delta_seconds);

    struct EventBinding {
        flecs::entity_t Type;
        std::shared_ptr<const void> Payload;
    };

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
    bool start_pending_ = false;
    bool dirty_ = false;
    const ecs_world_t* bound_world_ = nullptr;
    std::vector<EventBinding> events_;
    flecs::entity_t bound_root_ = 0;
    std::vector<Binding> bindings_;
};

} // namespace slop
