#pragma once

#include "engine/components/light.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <optional>
#include <vector>

namespace slop {

class Model;

struct RenderItem {
    // The caller keeps the model alive through rendering.
    const slop::Model& Model;
    glm::mat4 ModelToWorld;
};

struct SpriteRenderItem {
    glm::mat4 ModelToWorld;
    glm::vec2 Size;
    glm::vec4 Color;
};

struct RenderScene {
    std::vector<SpriteRenderItem> Sprites;
    std::vector<RenderItem> Items;
    std::optional<DirectionalLight> Sun;
    std::vector<PointLight> PointLights;
    std::vector<SpotLight> SpotLights;
};

} // namespace slop
