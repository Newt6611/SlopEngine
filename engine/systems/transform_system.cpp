#include "engine/systems/transform_system.h"

#include "engine/components/transform.h"
#include "engine/ecs/world.h"

#include <vector>

namespace slop {

void TransformSystem::OnUpdate(float) {
    struct Node {
        Entity Handle;
        const glm::mat4* ParentMatrix;
    };
    const glm::mat4 identity{1.0f};
    std::vector<Node> pending;
    GetWorld().EachEntity([&](Entity root) {
        if (root.GetParent()) {
            return;
        }
        pending.push_back({root, &identity});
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
    });
}

} // namespace slop
