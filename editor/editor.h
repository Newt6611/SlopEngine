#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <string_view>

namespace flecs {
struct world;
}

namespace slop {
// Include tags and runtime-only types that have no reflected struct fields.
struct Inspectable {};

using RegisterComponentsFn = void (*)(flecs::world&);

struct AnimationClip;

// Play mode only. Local sprite coordinates use pixels, with positive Y down.
// Sampling never writes a pose back to the editable scene.
struct SpritePreview {
    glm::vec2 Offset{};
    glm::vec2 Scale{1};
    glm::vec4 Tint{1};
    float Rotation = 0;
    bool Visible = true;
};

using SampleSpriteFn = bool (*)(std::string_view id, const AnimationClip& clip,
                                float seconds, SpritePreview& pose);

struct EditorConfig {
    // Called once for each new or opened scene, before its entities are created.
    RegisterComponentsFn RegisterComponents = nullptr;
    void (*RegisterPrefabs)(flecs::world&) = nullptr;
    SampleSpriteFn SampleSprite = nullptr;
};

int RunEditor(int argc, char** argv, EditorConfig config = {});
} // namespace slop
