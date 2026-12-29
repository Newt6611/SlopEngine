#pragma once

namespace flecs {
struct world;
}

namespace slop {
// Include tags and runtime-only types that have no reflected struct fields.
struct Inspectable {};

using RegisterComponentsFn = void (*)(flecs::world&);

struct EditorConfig {
    // Called once for each new or opened scene, before its entities are created.
    RegisterComponentsFn RegisterComponents = nullptr;
    void (*RegisterPrefabs)(flecs::world&) = nullptr;
};

int RunEditor(int argc, char** argv, EditorConfig config = {});
} // namespace slop
