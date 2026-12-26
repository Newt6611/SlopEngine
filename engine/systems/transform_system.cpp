#include "engine/systems/transform_system.h"

#include "engine/components/transform.h"
#include "engine/ecs/world.h"

#include <vector>

namespace slop {

flecs::system TransformSystem::Register(flecs::world& ecs) {
    return ecs.system<>()
        .kind<phase::Transform>()
        .immediate()
        .with<Entity::SceneEntity>()
        .without(flecs::ChildOf, flecs::Wildcard)
        .run([](flecs::iter& it) { detail::InvokeQuery(it, Update); });
}

void TransformSystem::Update(flecs::iter& it) {
    struct Node {
        Entity Handle;
        const glm::mat4* ParentMatrix;
    };
    const glm::mat4 identity{1.0f};
    std::vector<Node> pending;
    while (it.next()) {
        for (auto row : it) {
            pending.push_back({Entity(it.entity(row)), &identity});
            while (!pending.empty()) {
                auto [entity, matrix] = pending.back();
                pending.pop_back();
                if (entity.HasComponent<Transform>()) {
                    auto& transform = entity.GetComponent<Transform>();
                    transform.WorldMatrix = *matrix * transform.GetMatrix();
                    matrix = &transform.WorldMatrix;
                }
                // Grouping entities without a transform pass the nearest ancestor's matrix through.
                for (auto child : entity.GetChildren()) {
                    pending.push_back({child, matrix});
                }
            }
        }
    }
}

} // namespace slop
