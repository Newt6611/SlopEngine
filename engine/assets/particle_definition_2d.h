#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <string>

namespace slop {

// Version 1 emits from a circle. Times are seconds and angles are degrees.
struct ParticleDefinition2D {
    std::string Name;
    int Count = 120;
    float Duration = 1.8f;
    bool Loop = false;
    float Angle = 360.f;
    float MinVelocity = 120.f;
    float MaxVelocity = 320.f;
    glm::vec2 Gravity{0.f, 180.f};
    float Drag = 2.5f;
    float StartSize = 5.f;
    float EndSize = 0.f;
    glm::vec4 StartColor{1.f, 0.8f, 0.2f, 1.f};
    glm::vec4 EndColor{1.f, 0.1f, 0.f, 0.f};
};
} // namespace slop
