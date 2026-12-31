#pragma once

#include "engine/camera/camera.h"

#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace slop {
struct Model3D {
    std::string Path;
};

// The host supplies the active camera projection and drawable viewport size before gameplay.
struct Viewport3D {
    glm::vec2 Size{};
    glm::mat4 Projection{1.f};
};

struct Camera3D {
    float VerticalFov = 60.f;
    float Near = .1f;
    float Far = 100.f;
    float MinHorizontalFov = 0.f;

    [[nodiscard]] Camera MakeCamera(float aspect) const {
        Camera camera;
        const float minimum =
            2.f * std::atan(std::tan(glm::radians(MinHorizontalFov) * .5f) / aspect);
        camera.SetPerspective(std::max(glm::radians(VerticalFov), minimum), Near, Far);
        camera.SetAspectRatio(aspect);
        return camera;
    }
};
} // namespace slop
