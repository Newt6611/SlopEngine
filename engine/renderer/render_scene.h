#pragma once

#include "engine/camera/camera.h"
#include "engine/components/light.h"
#include "engine/rhi/graphics_pipeline.h"
#include "engine/rhi/sampler.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <optional>
#include <vector>

namespace slop {

class Model;
class Texture;
class Shader;

struct MeshRenderItem {
    // The caller keeps the model alive through rendering.
    const slop::Model& Model;
    glm::mat4 ModelToWorld;
    std::optional<std::size_t> MeshIndex{};
};

// Procedural quads use sprite vertices and no samplers. Fragment slot 0 holds
// the output encoding flag and client parameters packed into two 16-byte rows.
struct QuadEffect {
    const Shader* Fragment = nullptr;
    BlendMode Blend = BlendMode::STRAIGHT_ALPHA;
    glm::vec3 Parameters{0.0f};
    glm::vec4 ExtraParameters{0.0f};
    bool Rectangle = false;

    bool operator==(const QuadEffect&) const = default;
};

struct SpriteRenderItem {
    glm::mat4 ModelToWorld;
    glm::vec2 Size;
    glm::vec4 Color{1.0f};
    const slop::Texture* Texture = nullptr;
    glm::vec2 UVMin{0.0f};
    glm::vec2 UVMax{1.0f};
    glm::vec2 Pivot{0.5f};
    int Sorting = 0;
    QuadEffect Effect{};
    // Fraction of the outer radius. Zero draws a solid disk.
    std::optional<float> CircleInnerRadius{};
};

struct Rectangle2D;
struct Circle2D;
struct Line2D;

struct RenderScene {
    std::optional<Camera> View;
    bool PreviewLight = false;
    std::vector<SpriteRenderItem> SpriteItems;
    Filter SpriteFilter = Filter::NEAREST;
    std::vector<MeshRenderItem> MeshItems;
    std::optional<DirectionalLight> Sun;
    std::vector<PointLight> PointLights;
    std::vector<SpotLight> SpotLights;

    [[nodiscard]] bool HasMirroredMeshes() const;
    void AddRectangle(const Rectangle2D& rect, const glm::mat4& model);
    void AddCircle(const Circle2D& circle, const glm::mat4& model);
    void AddLine(const Line2D& line, const glm::mat4& model);

    void SortSprites() {
        if (!std::ranges::is_sorted(SpriteItems, {}, &SpriteRenderItem::Sorting)) {
            // Equal keys keep submission order for alpha blending.
            std::ranges::stable_sort(SpriteItems, {}, &SpriteRenderItem::Sorting);
        }
    }
};

} // namespace slop
