#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <optional>

namespace slop {

// Attach to a root camera. R restores the local pose from the first update.
struct FlyCameraController {
    float Speed = 3.0f;
    float Sensitivity = glm::radians(0.12f);
    bool EnableLightPreview = false;

private:
    friend class FlyCameraSystem;
    struct Pose {
        glm::vec3 Position;
        glm::quat Rotation;
    };
    std::optional<Pose> initial_;
};

} // namespace slop
