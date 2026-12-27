#pragma once

#include <map>
#include <string>
#include <string_view>

namespace slop {

struct AnimationClip;

// The clips must outlive the library and its players.
class AnimationLibrary final {
public:
    void AddClip(std::string name, const AnimationClip& clip);
    void AddClip(std::string, AnimationClip&&) = delete;
    [[nodiscard]] const AnimationClip& GetClip(std::string_view name) const;

private:
    std::map<std::string, const AnimationClip*, std::less<>> clips_;
};

} // namespace slop
