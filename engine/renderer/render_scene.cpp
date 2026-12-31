#include "engine/renderer/render_scene.h"

#include "engine/components/scene_2d.h"
#include "engine/renderer/model.h"
#include <glm/matrix.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace slop {

bool RenderScene::HasMirroredMeshes() const {
    return std::ranges::any_of(MeshItems, [](const MeshRenderItem& item) {
        return glm::determinant(glm::mat3(item.ModelToWorld)) < 0.0f ||
               (!item.MeshIndex &&
                std::ranges::any_of(item.Model.GetInstances(), &MeshInstance::Mirrored));
    });
}

void RenderScene::AddRectangle(const Rectangle2D& rect, const glm::mat4& model) {
    const float limit = .5f * std::min(rect.Size.x, rect.Size.y);
    if (limit <= 0)
        return;

    const float radius = std::clamp(rect.CornerRadius, 0.f, limit);
    const float border = std::clamp(rect.BorderWidth, 0.f, limit);
    SpriteRenderItem item{model, rect.Size, rect.Color};
    if (radius > 0 || border > 0) {
        // Normalize distances by height so the fragment shader only needs three scalars.
        item.Effect.Rectangle = true;
        item.Effect.Parameters = glm::vec3(rect.Size.x, radius, border) / rect.Size.y;
        item.Effect.ExtraParameters = rect.BorderColor;
    }
    SpriteItems.push_back(item);
}

void RenderScene::AddCircle(const Circle2D& circle, const glm::mat4& model) {
    if (circle.Radius <= 0 || circle.Thickness < 0)
        return;

    const float inner = circle.Thickness > 0 ? std::max(0.f, 1.f - circle.Thickness / circle.Radius)
                                             : 0.f;
    SpriteItems.push_back({.ModelToWorld = model,
                           .Size = glm::vec2(2 * circle.Radius),
                           .Color = circle.Color,
                           .CircleInnerRadius = inner});
}

void RenderScene::AddLine(const Line2D& line, const glm::mat4& model) {
    const auto delta = line.To - line.From;
    const float length = glm::length(delta);
    if (length == 0 || line.Thickness <= 0)
        return;

    // Orient the sprite's local X axis along the segment before applying the parent transform.
    const auto axis = delta / length;
    glm::mat4 local{1};
    local[0] = {axis.x, axis.y, 0, 0};
    local[1] = {-axis.y, axis.x, 0, 0};
    local[3] = glm::vec4((line.From + line.To) * .5f, 0, 1);
    SpriteItems.push_back({model * local, {length, line.Thickness}, line.Color});
}

} // namespace slop
