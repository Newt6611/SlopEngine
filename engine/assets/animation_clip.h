#pragma once

#include "engine/assets/easing.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstddef>
#include <string>
#include <variant>
#include <vector>

namespace slop {

enum class Interpolation { STEP, LINEAR };

template <typename T> struct Keyframe {
    double Time; // Seconds from the start of the clip.
    T Value;
    // Controls the segment from this key to the next.
    Interpolation Mode = Interpolation::LINEAR;
    Easing Curve = Easing::LINEAR;
};

template <typename T> class AnimationTrack {
public:
    AnimationTrack(std::string path, std::vector<Keyframe<T>> keys);

    [[nodiscard]] const std::string& GetPath() const { return path_; }
    [[nodiscard]] const std::vector<Keyframe<T>>& GetKeys() const { return keys_; }
    [[nodiscard]] double GetDuration() const { return keys_.back().Time; }
    [[nodiscard]] T Sample(double time) const;

private:
    std::string path_; // Relative to the player, e.g. "Body/Transform.Position".
    std::vector<Keyframe<T>> keys_;
};

enum class AnimationEventType { PLAY_AUDIO, PAUSE_AUDIO, STOP_AUDIO, PLAY_AUDIO_CUE };

struct AnimationEvent {
    double Time;
    AnimationEventType Type;
    std::string Target{}; // Empty targets the player. Otherwise a child path such as Body/Weapon.
    std::string Cue{}; // Extensionless asset path for PLAY_AUDIO_CUE.
};

struct AnimationClip {
    using Track =
        std::variant<AnimationTrack<float>, AnimationTrack<glm::vec2>, AnimationTrack<glm::vec3>,
                     AnimationTrack<glm::vec4>, AnimationTrack<glm::quat>>;

    explicit AnimationClip(std::vector<Track> tracks, std::vector<AnimationEvent> events = {});

    const std::vector<Track> Tracks;
    const std::vector<AnimationEvent> Events;
    const double Duration;
    [[nodiscard]] std::size_t GetRevision() const { return revision_; }

private:
    friend class AssetManager;
    std::size_t revision_ = 0;
};

} // namespace slop
