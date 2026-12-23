#include "engine/components/transform.h"

#include <glm/gtc/matrix_transform.hpp>

namespace slop {

glm::mat4 Transform::GetMatrix() const {
    const auto translation = glm::translate(glm::mat4{1.0f}, Position);
    const auto rotation = glm::mat4_cast(glm::normalize(Rotation));
    const auto scale = glm::scale(glm::mat4{1.0f}, Scale);
    return translation * rotation * scale;
}

} // namespace slop
