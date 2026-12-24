#include "engine/components/transform.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

namespace slop {

glm::mat4 Transform::GetMatrix() const {
    const auto translation = glm::translate(glm::mat4{1.0f}, Position);
    const auto rotation = glm::mat4_cast(glm::normalize(Rotation));
    const auto scale = glm::scale(glm::mat4{1.0f}, Scale);
    return translation * rotation * scale;
}

bool Transform::SetLocalMatrix(const glm::mat4& matrix) {
    // In T * R * S each basis column is a rotation axis multiplied by its scale.
    glm::mat3 axes{matrix};
    glm::vec3 scale;
    for (int i = 0; i < 3; ++i) {
        scale[i] = glm::length(axes[i]);
        if (!std::isfinite(scale[i]) || scale[i] == 0 || !std::isfinite(matrix[3][i])) {
            return false;
        }
        axes[i] /= scale[i];
    }

    // Rotated, non-uniform scales can introduce shear that local TRS cannot store.
    constexpr float tolerance = 1e-5f;
    if (std::abs(glm::dot(axes[0], axes[1])) > tolerance ||
        std::abs(glm::dot(axes[0], axes[2])) > tolerance ||
        std::abs(glm::dot(axes[1], axes[2])) > tolerance) {
        return false;
    }
    if (glm::determinant(axes) < 0) {
        scale.x = -scale.x;
        axes[0] = -axes[0];
    }

    Position = glm::vec3{matrix[3]};
    Rotation = glm::normalize(glm::quat_cast(axes));
    Scale = scale;
    return true;
}

} // namespace slop
