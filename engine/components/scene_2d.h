#pragma once

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <string>

namespace slop {
struct Offset2D {
    glm::vec2 Position{};
};

struct Bar2D {
    glm::vec2 Size{18, 2};
    glm::vec4 Color{1};
};

// Authored text on a 2D entity. Size and offset use the same units as Sprite2D.
// Text doubles as the preview when the game resolves a localization key.
struct Text2D {
    std::string Text;
    std::string Key;
    std::string FontPath;
    float Size = .25f;
    glm::vec2 Offset{};
    glm::vec4 Color{1};
    bool Centered = true;
};

// Local endpoints use world units with +Y up. Thickness scales with the entity.
struct Line2D {
    glm::vec2 From{-.5f, 0};
    glm::vec2 To{.5f, 0};
    float Thickness = .05f;
    glm::vec4 Color{1};
};

// Centered on the transform. Zero thickness fills the disk, positive values stroke inward.
struct Circle2D {
    float Radius = .5f;
    float Thickness = 0;
    glm::vec4 Color{1};
};

// Centered on the transform. The border extends inward from the outer edge.
struct Rectangle2D {
    glm::vec2 Size{1};
    glm::vec4 Color{1};
    float CornerRadius = 0;
    float BorderWidth = 0;
    glm::vec4 BorderColor{0, 0, 0, 1};
};

struct RectangleShadow {
    glm::vec2 Offset{0, -.05f};
    glm::vec4 Color{0, 0, 0, .5f};
};

struct Sprite2D {
    std::string TexturePath;
    glm::vec2 Size{1, 1};
    glm::vec4 Color{1};
};

// Optional asset links for a sprite effect triggered by the game.
struct SpriteEffect2D {
    std::string AnimationPath;
    std::string ParticlePath;
    // Project convention for converting animation translations to canvas coordinates.
    float PixelsPerUnit = 1.f;
    bool Loop = false; // Repeat the animation independently of the particle burst.
};

// Axis-aligned view in world units, centered on the entity.
struct Camera2D {
    glm::vec2 Size{16, 9};
};
} // namespace slop
