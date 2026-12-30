#include "engine/assets/animation_clip.h"

#include "engine/core/logger.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <type_traits>
#include <utility>

namespace slop {

template <typename T>
AnimationTrack<T>::AnimationTrack(std::string path, std::vector<Keyframe<T>> keys)
    : path_(std::move(path)), keys_(std::move(keys)) {
    if (path_.empty() || keys_.empty()) {
        log::Fatal("An animation track needs a property path and at least one key");
    }
    double previous = -1.0;
    for (auto& key : keys_) {
        if (!std::isfinite(key.Time) || key.Time < 0.0 || key.Time <= previous) {
            log::Fatal("Key times for {} must be finite, nonnegative and strictly increasing",
                       path_);
        }
        previous = key.Time;
        if constexpr (std::is_same_v<T, glm::quat>) {
            const float length = glm::length(key.Value);
            if (!std::isfinite(length) || length == 0.0f) {
                log::Fatal("Invalid rotation key for {}", path_);
            }
            key.Value /= length;
        }
    }
}

template <typename T> T AnimationTrack<T>::Sample(double time) const {
    if (!std::isfinite(time)) {
        log::Fatal("Animation sample time must be finite");
    }
    if (time <= keys_.front().Time)
        return keys_.front().Value;
    if (time >= keys_.back().Time)
        return keys_.back().Value;

    const auto next = std::ranges::upper_bound(keys_, time, {}, &Keyframe<T>::Time);
    const auto& current = *(next - 1);
    if (current.Mode == Interpolation::STEP)
        return current.Value;

    const float progress = static_cast<float>((time - current.Time) / (next->Time - current.Time));
    const float t = Ease(progress, current.Curve);
    if constexpr (std::is_same_v<T, glm::quat>) {
        // Follow the shortest rotation arc at the eased segment time.
        return glm::slerp(current.Value, next->Value, t);
    } else {
        return glm::mix(current.Value, next->Value, t);
    }
}

template class AnimationTrack<float>;
template class AnimationTrack<glm::vec2>;
template class AnimationTrack<glm::vec3>;
template class AnimationTrack<glm::vec4>;
template class AnimationTrack<glm::quat>;

namespace {
double ClipDuration(const std::vector<AnimationClip::Track>& tracks) {
    if (tracks.empty())
        log::Fatal("An animation clip needs at least one track");

    double duration = 0.0;
    for (const auto& track : tracks) {
        const double end = std::visit([](const auto& value) { return value.GetDuration(); }, track);
        duration = std::max(duration, end);
    }
    return duration;
}

std::vector<AnimationEvent> Timeline(std::vector<AnimationEvent> events) {
    for (auto& event : events) {
        if (!std::isfinite(event.Time) || event.Time < 0)
            log::Fatal("Animation event time must be finite and nonnegative");
        if (event.Type.empty() || event.Type.contains('\0'))
            log::Fatal("Expected an animation event name");
        for (const auto& [key, value] : event.Data)
            if (key.empty() || key.contains('\0') || value.contains('\0'))
                log::Fatal("Invalid field on animation event '{}'", event.Type);
        if (event.Type == "PlayAudioCue" || event.Type == "slop::PlayAudioCue") {
            auto& cue = event.Data["Cue"];
            const auto path = std::filesystem::path(cue).lexically_normal();
            if (path.empty() || path.has_root_path() || *path.begin() == ".." ||
                path.extension() == ".slop")
                log::Fatal("PlayAudioCue requires a relative cue asset path without .slop");
            cue = path.generic_string();
        }
        const auto& path = event.Target;
        if (path.starts_with('/') || path.ends_with('/') || path.contains("//") ||
            path.contains('\0'))
            log::Fatal("Invalid animation event target '{}'", path);
    }
    std::ranges::stable_sort(events, {}, &AnimationEvent::Time);
    return events;
}
} // namespace

AnimationClip::AnimationClip(std::vector<Track> tracks, std::vector<AnimationEvent> events)
    : Tracks(std::move(tracks)), Events(Timeline(std::move(events))),
      Duration(std::max(ClipDuration(Tracks), Events.empty() ? 0.0 : Events.back().Time)) {}

} // namespace slop
