#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace slop {

struct Transform {
    glm::vec3 Position{0.0f};
    glm::quat Rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 Scale{1.0f};

    // Updated by TransformSystem after gameplay has changed the local TRS.
    glm::mat4 WorldMatrix{1.0f};
    glm::quat WorldRotation{1.0f, 0.0f, 0.0f, 0.0f};

    [[nodiscard]] glm::mat4 GetMatrix() const;
    bool SetLocalMatrix(const glm::mat4& matrix);
};

} // namespace slop
