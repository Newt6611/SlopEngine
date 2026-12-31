#include "engine/physics/physics_debug_draw_2d.h"

#include "engine/components/scene_2d.h"
#include "engine/physics/physics_world_2d.h"
#include "engine/renderer/render_scene.h"

#include <box2d/box2d.h>
#include <glm/gtc/matrix_transform.hpp>

namespace slop {
namespace {

constexpr float thickness = .035f;

glm::vec2 Position(b2Pos p) { return {static_cast<float>(p.x), static_cast<float>(p.y)}; }

glm::vec4 Color(b2HexColor rgb) {
    return glm::vec4((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255) / 255.f;
}

void Circle(RenderScene& scene, b2Pos center, float radius, float stroke, glm::vec4 color) {
    const auto model = glm::translate(glm::mat4{1}, glm::vec3(Position(center), 0));
    scene.AddCircle({radius, stroke, color}, model);
}

} // namespace

void DrawPhysics2D(const flecs::world& world, RenderScene& scene) {
    const auto* physics = world.try_get<PhysicsWorld2D>();
    if (!physics)
        return;

    auto draw = b2DefaultDebugDraw();
    draw.context = &scene;
    draw.drawShapes = true;
    draw.drawContacts = true;
    draw.drawContactNormals = true;
    draw.DrawSolidPolygonFcn = [](b2WorldTransform pose, const b2Vec2* vertices, int count, float,
                                  b2HexColor color, void* context) {
        auto& output = *static_cast<RenderScene*>(context);
        auto from = Position(b2TransformWorldPoint(pose, vertices[count - 1]));
        for (int i = 0; i < count; ++i) {
            const auto to = Position(b2TransformWorldPoint(pose, vertices[i]));
            output.AddLine({from, to, thickness, Color(color)}, glm::mat4{1});
            from = to;
        }
    };
    draw.DrawSolidCircleFcn = [](b2WorldTransform pose, b2Vec2 center, float radius,
                                 b2HexColor color, void* context) {
        Circle(*static_cast<RenderScene*>(context), b2TransformWorldPoint(pose, center), radius,
               thickness, Color(color));
    };
    draw.DrawPointFcn = [](b2Pos point, float, b2HexColor, void* context) {
        Circle(*static_cast<RenderScene*>(context), point, .055f, 0, {1, .2f, .1f, 1});
    };
    draw.DrawLineFcn = [](b2Pos from, b2Pos to, b2HexColor, void* context) {
        static_cast<RenderScene*>(context)->AddLine(
            {Position(from), Position(to), thickness, {0, 1, 1, 1}}, glm::mat4{1});
    };
    b2World_Draw(physics->GetId(), &draw);
}

} // namespace slop
