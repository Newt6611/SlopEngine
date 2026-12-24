#pragma once

#include "engine/camera/camera.h"
#include "engine/renderer/render_scene.h"

#include <optional>

namespace slop {

struct Sprite;

// Positions are measured from the top left of the logical canvas, with Y increasing down.
class Canvas2D final {
public:
    explicit Canvas2D(glm::vec2 logical_size);

    // Clear the previous draw list and fit the canvas into the current drawable.
    void Begin(glm::ivec2 drawable_size);
    [[nodiscard]] std::optional<glm::vec2> ToCanvas(glm::vec2 drawable_position) const;

    void DrawSprite(const Sprite& sprite, glm::vec2 position, glm::vec2 size,
                    glm::vec4 tint = glm::vec4{1.0f});
    void FillRect(glm::vec2 position, glm::vec2 size, glm::vec4 color);
    void DrawRect(glm::vec2 position, glm::vec2 size, glm::vec4 color, float thickness = 1.0f);
    void DrawLine(glm::vec2 from, glm::vec2 to, glm::vec4 color, float thickness = 1.0f);

    [[nodiscard]] const RenderScene& GetScene() const { return scene_; }
    [[nodiscard]] const Camera& GetCamera() const { return camera_; }

private:
    glm::vec2 size_;
    glm::vec2 offset_{0.0f};
    float scale_ = 0.0f;
    Camera camera_;
    RenderScene scene_;
};

} // namespace slop
