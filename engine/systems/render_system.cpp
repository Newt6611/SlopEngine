#include "engine/systems/render_system.h"

#include "engine/assets/scene.h"
#include "engine/assets/sprite.h"
#include "engine/components/button_motion.h"
#include "engine/components/button_style.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/scene_2d.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"
#include "engine/physics/physics_debug_draw_2d.h"

#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace slop {

flecs::system RenderSystem::Register(flecs::world& ecs) {
    return ecs.system<>().kind<phase::RenderExtract>().immediate().run(
        [this](flecs::iter& it) { GuardCallback(it, [&] { Update(it.world()); }); });
}

void RenderSystem::Update(const flecs::world& ecs) {
    scene_.View.reset();
    scene_.PreviewLight = false;
    scene_.MeshItems.clear();
    scene_.SpriteItems.clear();
    scene_.Sun.reset();
    scene_.PointLights.clear();
    scene_.SpotLights.clear();

    int active_count = 0;
    ecs.query<const ActiveCamera, const Camera, const Transform>().each(
        [&](const ActiveCamera& active, const Camera& camera, const Transform& pose) {
            ++active_count;
            scene_.View = camera;
            scene_.View->SetPosition(glm::vec3{pose.WorldMatrix[3]});
            scene_.View->SetRotation(pose.WorldRotation);
            scene_.PreviewLight = active.PreviewLight;
        });
    if (active_count > 1) {
        log::Fatal("The renderer supports at most one active camera");
    }

    ecs.query<const Transform, const MeshRenderer>().each(
        [&](flecs::entity entity, const Transform& transform, const MeshRenderer& mesh) {
            if (!IsSceneVisible(entity))
                return;
            // A collapsed axis makes the normal matrix singular.
            if (glm::determinant(glm::mat3{transform.WorldMatrix}) == 0) {
                return;
            }
            scene_.MeshItems.push_back({mesh.Model.get(), transform.WorldMatrix, mesh.MeshIndex});
        });
    ecs.query<const Transform, const SpriteRenderer>().each(
        [&](flecs::entity entity, const Transform& transform, const SpriteRenderer& renderer) {
            if (!IsSceneVisible(entity))
                return;
            const auto sprite = renderer.Sprite ? *renderer.Sprite : Sprite{};
            glm::vec2 size{1.0f};
            if (renderer.Size) {
                size = *renderer.Size;
            } else if (sprite.Texture) {
                const float ppu = renderer.PixelsPerUnit;
                if (!std::isfinite(ppu) || ppu <= 0.0f) {
                    log::Fatal("Sprite PixelsPerUnit must be finite and positive");
                }
                size = sprite.PixelSize / ppu;
            }
            scene_.SpriteItems.push_back({transform.WorldMatrix, size, renderer.Color,
                                          sprite.Texture, sprite.UVMin, sprite.UVMax,
                                          renderer.Pivot, renderer.Sorting});
        });
    ecs.query<const Transform, const Rectangle2D>().each(
        [&](flecs::entity entity, const Transform& transform, const Rectangle2D& rect) {
            if (!IsSceneVisible(entity))
                return;
            auto model = transform.WorldMatrix;
            auto panel = rect;
            if (const auto* button = entity.try_get<Button>()) {
                if (const auto* style = entity.try_get<ButtonStyle>())
                    panel = style->Resolve(rect, *button);
                if (const auto* motion = entity.try_get<ButtonMotion>())
                    model = glm::translate(model, glm::vec3(0, motion->CurrentY, 0));
            }
            scene_.AddRectangle(panel, model);
        });
    ecs.query<const Transform, const Line2D>().each(
        [&](flecs::entity entity, const Transform& transform, const Line2D& line) {
            if (!IsSceneVisible(entity))
                return;
            scene_.AddLine(line, transform.WorldMatrix);
        });
    ecs.query<const Transform, const Circle2D>().each(
        [&](flecs::entity entity, const Transform& transform, const Circle2D& circle) {
            if (!IsSceneVisible(entity))
                return;
            scene_.AddCircle(circle, transform.WorldMatrix);
        });
    scene_.SortSprites();
    if (ecs.has<PhysicsDebugDraw2D>())
        DrawPhysics2D(ecs, scene_);

    // Without a Transform the light is already in world space.
    ecs.query<const DirectionalLight, const Transform*>().each(
        [&](flecs::entity entity, const DirectionalLight& light, const Transform* pose) {
            if (!IsSceneVisible(entity))
                return;
            if (scene_.Sun) {
                log::Fatal("The renderer supports at most one directional light");
            }
            scene_.Sun = light;
            if (pose) {
                scene_.Sun->SurfaceToLight = pose->WorldRotation * light.SurfaceToLight;
            }
        });
    ecs.query<const PointLight, const Transform*>().each(
        [&](flecs::entity entity, const PointLight& light, const Transform* pose) {
            if (!IsSceneVisible(entity))
                return;
            auto& item = scene_.PointLights.emplace_back(light);
            if (pose) {
                item.Position = glm::vec3{pose->WorldMatrix * glm::vec4{light.Position, 1}};
            }
        });
    ecs.query<const SpotLight, const Transform*>().each(
        [&](flecs::entity entity, const SpotLight& light, const Transform* pose) {
            if (!IsSceneVisible(entity))
                return;
            auto& item = scene_.SpotLights.emplace_back(light);
            if (pose) {
                item.Position = glm::vec3{pose->WorldMatrix * glm::vec4{light.Position, 1}};
                item.Forward = pose->WorldRotation * light.Forward;
            }
        });
}

} // namespace slop
