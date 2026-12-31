#pragma once

#include <flecs.h>

namespace slop {

struct RenderScene;

// Add this tag to the world to overlay Box2D diagnostics on the 2D scene.
struct PhysicsDebugDraw2D {};

void DrawPhysics2D(const flecs::world& world, RenderScene& scene);

} // namespace slop
