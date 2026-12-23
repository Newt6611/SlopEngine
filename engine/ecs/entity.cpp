#include "engine/ecs/entity.h"

namespace slop {

Entity::Entity(entt::handle handle) : handle_(handle) {}

bool Entity::IsValid() const { return handle_.valid(); }

} // namespace slop
