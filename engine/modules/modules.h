#pragma once

#include "engine/systems/render_system.h"

#include <flecs.h>

namespace slop {

class AssetManager;
class Canvas2D;
class Input;
class Localization;

struct CoreModule {
    explicit CoreModule(flecs::world& ecs);
};

struct Physics2DModule {
    explicit Physics2DModule(flecs::world& ecs);
};

struct Physics3DModule {
    explicit Physics3DModule(flecs::world& ecs);
};

struct TransformModule {
    explicit TransformModule(flecs::world& ecs);
};

struct CameraModule {
    explicit CameraModule(flecs::world& ecs);
};

struct AudioResources {
    const AssetManager& Assets;
};

struct AudioModule {
    using Resources = AudioResources;
    explicit AudioModule(flecs::world& ecs);
};

struct AnimationModule {
    explicit AnimationModule(flecs::world& ecs);
};

struct ParticleResources {
    Canvas2D& Canvas;
};

struct ParticleModule {
    using Resources = ParticleResources;
    explicit ParticleModule(flecs::world& ecs);
};

struct RenderModule {
    explicit RenderModule(flecs::world& ecs);
    RenderModule(const RenderModule&) = delete;
    RenderModule& operator=(const RenderModule&) = delete;
    RenderSystem Rendering;
};

struct UIResources {
    Canvas2D& Canvas;
    const Input* Controls = nullptr;
};

struct UIModule {
    using Resources = UIResources;
    explicit UIModule(flecs::world& ecs);
};

struct LocalizationResources {
    const Localization& Catalog;
};

struct LocalizationModule {
    using Resources = LocalizationResources;
    explicit LocalizationModule(flecs::world& ecs);
};

} // namespace slop
