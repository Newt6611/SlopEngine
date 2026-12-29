#pragma once

#include "engine/assets/animation_clip.h"

#include <filesystem>

namespace slop {

// Version 1 animation_clip files store property tracks. Playback settings belong to the player.
[[nodiscard]] AnimationClip LoadAnimationClip(const std::filesystem::path& path);
void SaveAnimationClip(const std::filesystem::path& path, const AnimationClip& clip,
                       const std::filesystem::path& preview_sprite = {});

} // namespace slop
