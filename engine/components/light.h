#pragma once

#include <glm/vec3.hpp>

namespace slop {

// Positions and directions are local when a Transform is present, world-space otherwise.
struct DirectionalLight {
    // Direction from the surface toward the light.
    glm::vec3 SurfaceToLight{0.0f, 1.0f, 0.0f};
    glm::vec3 Color{1.0f};
    float Intensity = 1.0f;
};

struct PointLight {
    glm::vec3 Position{0.0f};
    glm::vec3 Color{1.0f};
    float Intensity = 1.0f;
};

struct SpotLight {
    glm::vec3 Position{0.0f};
    // Unit vector along the cone axis, pointing away from the light.
    glm::vec3 Forward{0.0f, 0.0f, -1.0f};
    glm::vec3 Color{1.0f};
    float Intensity = 1.0f;
    float InnerCutoffDegrees = 15.0f;
    float OuterCutoffDegrees = 25.0f;
};

} // namespace slop
