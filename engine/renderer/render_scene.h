#pragma once

#include "engine/components/light.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <optional>
#include <vector>

namespace slop {

class Model;
class Texture;

struct MeshRenderItem {
    // The caller keeps the model alive through rendering.
    const slop::Model& Model;
    glm::mat4 ModelToWorld;
};

struct SpriteRenderItem {
    glm::mat4 ModelToWorld;
    glm::vec2 Size;
    glm::vec4 Color{1.0f};
    const slop::Texture* Texture = nullptr;
    glm::vec2 UVMin{0.0f};
    glm::vec2 UVMax{1.0f};
    glm::vec2 Pivot{0.5f};
};

struct RenderScene {
    std::vector<SpriteRenderItem> SpriteItems;
    std::vector<MeshRenderItem> MeshItems;
    std::optional<DirectionalLight> Sun;
    std::vector<PointLight> PointLights;
    std::vector<SpotLight> SpotLights;
};

} // namespace slop
