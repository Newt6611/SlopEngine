#pragma once

#include <glm/vec3.hpp>

namespace slop {

struct DirectionalLight {
    // World-space direction from the surface toward the light.
    glm::vec3 Direction{0.0f, 1.0f, 0.0f};
    glm::vec3 Color{1.0f};
    float Intensity = 1.0f;
};

struct PointLight {
    glm::vec3 Position{0.0f};
    glm::vec3 Color{1.0f};
    float Intensity = 1.0f;
};

} // namespace slop
