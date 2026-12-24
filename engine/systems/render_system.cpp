#include "engine/systems/render_system.h"

#include "engine/assets/sprite.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/world.h"

#include <cmath>

namespace slop {

void RenderSystem::OnUpdate(float) {
    scene_.MeshItems.clear();
    scene_.SpriteItems.clear();
    scene_.Sun.reset();
    scene_.PointLights.clear();
    scene_.SpotLights.clear();

    const auto& world = GetWorld();
    world.Each<Transform, MeshRenderer>([&](const Transform& transform, const MeshRenderer& mesh) {
        // A collapsed axis makes the normal matrix singular.
        if (transform.Scale.x == 0 || transform.Scale.y == 0 || transform.Scale.z == 0) {
            return;
        }
        scene_.MeshItems.push_back({mesh.Model.get(), transform.GetMatrix()});
    });
    world.Each<Transform, SpriteRenderer>(
        [&](const Transform& transform, const SpriteRenderer& renderer) {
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
            scene_.SpriteItems.push_back({transform.GetMatrix(), size, renderer.Color,
                                          sprite.Texture, sprite.UVMin, sprite.UVMax,
                                          renderer.Pivot, renderer.Sorting});
        });
    scene_.SortSprites();

    world.Each<DirectionalLight>([&](const DirectionalLight& light) {
        if (scene_.Sun) {
            log::Fatal("The renderer supports at most one directional light");
        }
        scene_.Sun = light;
    });
    world.Each<PointLight>([&](const PointLight& light) { scene_.PointLights.push_back(light); });
    world.Each<SpotLight>([&](const SpotLight& light) { scene_.SpotLights.push_back(light); });
}

} // namespace slop
