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
        const Transform* Parent;
    };
    std::vector<Node> pending;
    while (it.next()) {
        for (auto row : it) {
            pending.push_back({Entity(it.entity(row)), nullptr});
            while (!pending.empty()) {
                auto [entity, parent] = pending.back();
                pending.pop_back();
                if (entity.HasComponent<Transform>()) {
                    auto& transform = entity.GetComponent<Transform>();
                    transform.WorldMatrix = transform.GetMatrix();
                    transform.WorldRotation = glm::normalize(transform.Rotation);
                    if (parent) {
                        transform.WorldMatrix = parent->WorldMatrix * transform.WorldMatrix;
                        transform.WorldRotation =
                            glm::normalize(parent->WorldRotation * transform.WorldRotation);
                    }
                    parent = &transform;
                }
                // Grouping entities without a transform pass the nearest ancestor's matrix through.
                for (auto child : entity.GetChildren()) {
                    pending.push_back({child, parent});
                }
            }
        }
    }
}

} // namespace slop
