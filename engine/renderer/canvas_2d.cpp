#include "engine/renderer/canvas_2d.h"

#include "engine/assets/font.h"
#include "engine/core/logger.h"

#include <SDL3/SDL_stdinc.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace slop {
namespace {

glm::mat4 At(glm::vec2 center) {
    return glm::translate(glm::mat4{1.0f}, {center.x, -center.y, 0.0f});
}

} // namespace

Canvas2D::Canvas2D(glm::vec2 logical_size) : size_(logical_size) {
    if (!std::isfinite(size_.x) || !std::isfinite(size_.y) || size_.x <= 0 || size_.y <= 0) {
        log::Fatal("Canvas dimensions must be finite and positive");
    }
    camera_.SetPosition({size_.x * 0.5f, -size_.y * 0.5f, 1.0f});
}

void Canvas2D::Begin(glm::ivec2 drawable_size) {
    scene_.SpriteItems.clear();
    scene_.SpriteFilter = Filter::NEAREST;
    if (drawable_size.x <= 0 || drawable_size.y <= 0) {
        scale_ = 0.0f;
        return;
    }

    const glm::vec2 pixels{drawable_size};
    scale_ = std::min(pixels.x / size_.x, pixels.y / size_.y);
    offset_ = (pixels - size_ * scale_) * 0.5f;
    camera_.SetAspectRatio(pixels.x / pixels.y);
    camera_.SetOrthographic(pixels.y / scale_, 0.0f, 2.0f);
}

glm::vec2 Canvas2D::SnapToPixel(glm::vec2 position) const {
    if (scale_ == 0.0f) {
        return position;
    }
    return (glm::round(position * scale_ + offset_) - offset_) / scale_;
}

std::optional<glm::vec2> Canvas2D::ToCanvas(glm::vec2 drawable_position) const {
    if (scale_ == 0.0f) {
        return std::nullopt;
    }
    auto point = (drawable_position - offset_) / scale_;
    if (pointer_mapping_ && point.x >= 0 && point.y >= 0 && point.x < size_.x &&
        point.y < size_.y) {
        point = pointer_mapping_(point / size_) * size_;
    }
    if (point.x < 0 || point.y < 0 || point.x >= size_.x || point.y >= size_.y) {
        return std::nullopt;
    }
    return point;
}

void Canvas2D::DrawText(Font& font, std::string_view text, glm::vec2 position, glm::vec4 color,
                        float scale, TextAlign align, float max_width) {
    while (!text.empty()) {
        const auto line = font.NextLine(text, scale, max_width);
        float left = position.x;
        if (align != TextAlign::LEFT) {
            left -= align == TextAlign::CENTER ? line.Width * 0.5f : line.Width;
        }

        auto cursor = line.Text.data();
        auto remaining = line.Text.size();
        float pen = 0.0f;
        char32_t previous = 0;
        while (remaining) {
            const auto codepoint = SDL_StepUTF8(&cursor, &remaining);
            if (!codepoint) {
                return;
            }
            if (codepoint == '\r') {
                continue;
            }
            pen += font.Kerning(previous, codepoint);
            previous = codepoint;
            const auto& glyph = font.GetGlyph(codepoint);
            if (glyph.Image.Texture) {
                const glm::vec2 origin{left + std::round(pen) * scale, position.y};
                DrawSprite(glyph.Image, origin + glyph.Offset * scale,
                           glyph.Image.PixelSize * scale, color);
            }
            pen += glyph.Advance;
        }

        position.y += font.GetLineHeight() * scale;
    }
}

void Canvas2D::DrawSprite(const Sprite& sprite, glm::vec2 position, glm::vec2 size, glm::vec4 tint,
                          float rotation_radians) {
    if (size.x <= 0 || size.y <= 0) {
        return;
    }
    auto transform = At(position + size * 0.5f);
    // Canvas coordinates grow downwards, so positive angles rotate clockwise.
    if (rotation_radians != 0)
        transform = glm::rotate(transform, -rotation_radians, glm::vec3{0, 0, 1});
    scene_.SpriteItems.push_back(
        {transform, size, tint, sprite.Texture, sprite.UVMin, sprite.UVMax});
}

void Canvas2D::DrawSpriteClipped(const Sprite& sprite, glm::vec2 position, glm::vec2 size,
                                 glm::vec2 clip_min, glm::vec2 clip_max, glm::vec4 tint) {
    const auto first = glm::max(position, clip_min);
    const auto last = glm::min(position + size, clip_max);
    if (last.x <= first.x || last.y <= first.y)
        return;

    // Interpolate within the sprite's own atlas region.
    auto visible = sprite;
    visible.UVMin = glm::mix(sprite.UVMin, sprite.UVMax, (first - position) / size);
    visible.UVMax = glm::mix(sprite.UVMin, sprite.UVMax, (last - position) / size);
    DrawSprite(visible, first, last - first, tint);
}

void Canvas2D::TransformSprites(std::size_t first_item, glm::vec2 pivot, glm::vec2 scale,
                                float rotation_radians, glm::vec2 translation) {
    auto transform = glm::rotate(At(pivot + translation), -rotation_radians, glm::vec3{0, 0, 1});
    transform = glm::scale(transform, glm::vec3{scale, 1}) * At(-pivot);
    TransformSprites(first_item, transform);
}

void Canvas2D::TransformSprites(std::size_t first_item, const glm::mat4& transform) {
    for (auto i = first_item; i < scene_.SpriteItems.size(); ++i) {
        auto& model = scene_.SpriteItems[i].ModelToWorld;
        model = transform * model;
    }
}

void Canvas2D::DrawQuad(glm::vec2 position, glm::vec2 size, glm::vec4 color, QuadEffect effect) {
    if (size.x <= 0 || size.y <= 0 || color.a <= 0)
        return;
    scene_.SpriteItems.push_back({.ModelToWorld = At(position + size * 0.5f),
                                  .Size = size,
                                  .Color = color,
                                  .Effect = effect});
}

void Canvas2D::FillRect(glm::vec2 position, glm::vec2 size, glm::vec4 color) {
    DrawSprite(Sprite{}, position, size, color);
}

void Canvas2D::DrawRect(glm::vec2 position, glm::vec2 size, glm::vec4 color, float thickness) {
    if (thickness <= 0) {
        return;
    }
    if (2 * thickness >= std::min(size.x, size.y)) {
        FillRect(position, size, color);
        return;
    }
    // Keep the four strips disjoint so translucent corners are blended only once.
    const glm::vec2 horizontal{size.x, thickness};
    const glm::vec2 vertical{thickness, size.y - 2 * thickness};
    FillRect(position, horizontal, color);
    FillRect(position + glm::vec2{0, size.y - thickness}, horizontal, color);
    FillRect(position + glm::vec2{0, thickness}, vertical, color);
    FillRect(position + glm::vec2{size.x - thickness, thickness}, vertical, color);
}

void Canvas2D::DrawLine(glm::vec2 from, glm::vec2 to, glm::vec4 color, float thickness) {
    const auto delta = to - from;
    const float length = glm::length(delta);
    if (length == 0 || thickness <= 0) {
        return;
    }
    const auto transform =
        glm::rotate(At((from + to) * 0.5f), std::atan2(-delta.y, delta.x), glm::vec3{0, 0, 1});
    scene_.SpriteItems.push_back({transform, {length, thickness}, color});
}

} // namespace slop
