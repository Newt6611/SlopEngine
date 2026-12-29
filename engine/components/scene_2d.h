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
};

// Axis-aligned view in world units, centered on the entity.
struct Camera2D {
    glm::vec2 Size{16, 9};
};
} // namespace slop
