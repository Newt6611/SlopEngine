#pragma once

namespace flecs {
struct world;
}

namespace slop {

// Tags and runtime-only types can appear in the Inspector without reflected fields.
struct Inspectable {};

// Returned by value from the game's C entry point. The host owns each world.
struct GameModule {
    void (*RegisterComponents)(flecs::world&);
    void (*RegisterPrefabs)(flecs::world&);
    // Runtime hosts opt in after installing the resources for this world.
    void (*RegisterSystems)(flecs::world&);
    // Runs once after system registration, before the first frame. Skipped in edit mode.
    void (*OnStart)(flecs::world&);
};

using CreateGameModuleFn = GameModule (*)();

} // namespace slop
