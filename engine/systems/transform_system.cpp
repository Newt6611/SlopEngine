#include "engine/systems/transform_system.h"

#include "engine/components/transform.h"
#include "engine/ecs/phases.h"

namespace slop {

flecs::system TransformSystem::Register(flecs::world& ecs) {
    // Cascade finds the nearest transformed ancestor, including across grouping nodes.
    return ecs.system<Transform, const Transform*>()
        .kind<phase::Transform>()
        .term_at(1)
        .cascade(flecs::ChildOf)
        .each([](Transform& transform, const Transform* parent) {
            transform.WorldMatrix = transform.GetMatrix();
            transform.WorldRotation = glm::normalize(transform.Rotation);
            if (parent) {
                transform.WorldMatrix = parent->WorldMatrix * transform.WorldMatrix;
                transform.WorldRotation =
                    glm::normalize(parent->WorldRotation * transform.WorldRotation);
            }
        });
}

} // namespace slop
