#pragma once

#include "engine/camera/camera.h"
#include "engine/renderer/render_scene.h"
#include "engine/renderer/text_align.h"

#include <cstddef>
#include <optional>
#include <string_view>

namespace slop {

class Font;
struct Sprite;

// Positions are measured from the top left of the logical canvas, with Y increasing down.
class Canvas2D final {
public:
    explicit Canvas2D(glm::vec2 logical_size);

    // Clear the previous draw list and fit the canvas into the current drawable.
    void Begin(glm::ivec2 drawable_size);
    // Applies to the entire draw list until the next Begin.
    void SetSpriteFilter(Filter filter) { scene_.SpriteFilter = filter; }
    // Restore a saved draw list without replacing the current viewport or camera.
    void RestoreSprites(const RenderScene& snapshot) {
        scene_.SpriteItems = snapshot.SpriteItems;
        scene_.SpriteFilter = snapshot.SpriteFilter;
    }
    [[nodiscard]] glm::vec2 SnapToPixel(glm::vec2 position) const;
    // Map normalized display coordinates back to source UVs for warped displays.
    using PointerMapping = glm::vec2 (*)(glm::vec2);
    void SetPointerMapping(PointerMapping mapping) { pointer_mapping_ = mapping; }
    [[nodiscard]] std::optional<glm::vec2> ToCanvas(glm::vec2 drawable_position) const;

    // Position anchors each line horizontally and the first line at its top.
    void DrawText(Font& font, std::string_view text, glm::vec2 position,
                  glm::vec4 color = glm::vec4{1.0f}, float scale = 1.0f,
                  TextAlign align = TextAlign::LEFT, float max_width = 0.0f);
    void DrawSprite(const Sprite& sprite, glm::vec2 position, glm::vec2 size,
                    glm::vec4 tint = glm::vec4{1.0f}, float rotation_radians = 0.0f);
    // Clip an unrotated sprite to a rectangle in logical canvas coordinates.
    // Position and size describe the full sprite, including the hidden part.
    void DrawSpriteClipped(const Sprite& sprite, glm::vec2 position, glm::vec2 size,
                           glm::vec2 clip_min, glm::vec2 clip_max,
                           glm::vec4 tint = glm::vec4{1.0f});
    // Scale and rotate around the canvas pivot, then translate the group.
    void TransformSprites(std::size_t first_item, glm::vec2 pivot, glm::vec2 scale,
                          float rotation_radians, glm::vec2 translation = {});
    // Apply an affine transform in render coordinates (+Y up) to a group of sprites.
    void TransformSprites(std::size_t first_item, const glm::mat4& transform);
    void DrawQuad(glm::vec2 position, glm::vec2 size, glm::vec4 color, QuadEffect effect);
    void FillRect(glm::vec2 position, glm::vec2 size, glm::vec4 color);
    void DrawRect(glm::vec2 position, glm::vec2 size, glm::vec4 color, float thickness = 1.0f);
    // Scene geometry uses render coordinates (+Y up), like TransformSprites.
    void DrawRectangle(const Rectangle2D& rect, const glm::mat4& model,
                       const RectangleShadow* shadow = nullptr) {
        scene_.AddRectangle(rect, model, shadow);
    }
    void DrawCircle(const Circle2D& circle, const glm::mat4& model) {
        scene_.AddCircle(circle, model);
    }
    void DrawLine(const Line2D& line, const glm::mat4& model) { scene_.AddLine(line, model); }
    void DrawCircle(glm::vec2 center, float radius, glm::vec4 color, float thickness = 0);
    void DrawLine(glm::vec2 from, glm::vec2 to, glm::vec4 color, float thickness = 1.0f);

    [[nodiscard]] glm::vec2 GetLogicalSize() const { return size_; }
    [[nodiscard]] const RenderScene& GetScene() const { return scene_; }
    [[nodiscard]] const Camera& GetCamera() const { return camera_; }

private:
    PointerMapping pointer_mapping_ = nullptr;
    glm::vec2 size_;
    glm::vec2 offset_{0.0f};
    float scale_ = 0.0f;
    Camera camera_;
    RenderScene scene_;
};

} // namespace slop
