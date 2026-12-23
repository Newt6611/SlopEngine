#include "engine/systems/render_system.h"

#include "engine/components/mesh_renderer.h"
#include "engine/components/transform.h"
#include "engine/ecs/world.h"

namespace slop {

void RenderSystem::OnUpdate(float) {
    items_.clear();
    point_lights_.clear();
    spot_lights_.clear();

    const auto& world = GetWorld();
    world.Each<Transform, MeshRenderer>([&](const Transform& transform, const MeshRenderer& mesh) {
        // A collapsed axis makes the normal matrix singular.
        if (transform.Scale.x == 0 || transform.Scale.y == 0 || transform.Scale.z == 0) {
            return;
        }
        items_.push_back({mesh.Model.get(), transform.GetMatrix()});
    });
    world.Each<PointLight>([&](const PointLight& light) { point_lights_.push_back(light); });
    world.Each<SpotLight>([&](const SpotLight& light) { spot_lights_.push_back(light); });
}

} // namespace slop
