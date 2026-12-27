#include "engine/assets/animation_library.h"

#include "engine/core/logger.h"

namespace slop {

void AnimationLibrary::AddClip(std::string name, const AnimationClip& clip) {
    if (name.empty()) {
        log::Fatal("Animation clip name cannot be empty");
    }
    if (!clips_.try_emplace(name, &clip).second) {
        log::Fatal("Animation clip '{}' is already registered", name);
    }
}

const AnimationClip& AnimationLibrary::GetClip(std::string_view name) const {
    const auto it = clips_.find(name);
    if (it == clips_.end()) {
        log::Fatal("Unknown animation clip '{}'", name);
    }
    return *it->second;
}

} // namespace slop
