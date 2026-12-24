#include "engine/assets/sprite_animation_library.h"

#include "engine/core/logger.h"

namespace slop {

void SpriteAnimationLibrary::AddClip(std::string name, const SpriteAnimationClip& clip) {
    if (name.empty()) {
        log::Fatal("Animation clip name cannot be empty");
    }
    if (!clips_.try_emplace(name, Entry{clip}).second) {
        log::Fatal("Animation clip '{}' is already registered", name);
    }
}

const SpriteAnimationLibrary::Entry& SpriteAnimationLibrary::GetEntry(std::string_view name) const {
    const auto it = clips_.find(name);
    if (it == clips_.end()) {
        log::Fatal("Unknown animation clip '{}'", name);
    }
    return it->second;
}

const SpriteAnimationClip& SpriteAnimationLibrary::GetClip(std::string_view name) const {
    return GetEntry(name).Clip;
}

} // namespace slop
