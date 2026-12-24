#pragma once

#include <map>
#include <string>
#include <string_view>

namespace slop {

struct SpriteAnimationClip;

// Clips are borrowed. Keep the library and its clips alive while animators use them.
class SpriteAnimationLibrary final {
public:
    void AddClip(std::string name, const SpriteAnimationClip& clip);
    void AddClip(std::string, SpriteAnimationClip&&) = delete;
    [[nodiscard]] const SpriteAnimationClip& GetClip(std::string_view name) const;

private:
    friend class SpriteAnimator;

    // Each name has a stable identity even when two names share the same clip.
    struct Entry {
        const SpriteAnimationClip& Clip;
    };
    [[nodiscard]] const Entry& GetEntry(std::string_view name) const;

    std::map<std::string, Entry, std::less<>> clips_;
};

} // namespace slop
