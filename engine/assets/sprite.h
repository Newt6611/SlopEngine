#pragma once

#include <glm/vec2.hpp>

#include <cstdint>

namespace slop {

class Texture;

// Pixel coordinates start at the top-left corner of the texture.
struct SpriteRect {
    std::uint32_t X;
    std::uint32_t Y;
    std::uint32_t Width;
    std::uint32_t Height;
};

// A sprite borrows a texture and selects a region in normalized UV coordinates.
struct Sprite {
    Sprite() = default;
    explicit Sprite(const slop::Texture& texture);
    Sprite(const slop::Texture& texture, SpriteRect rect);

    const slop::Texture* Texture = nullptr;
    glm::vec2 PixelSize{0.0f};
    glm::vec2 UVMin{0.0f};
    glm::vec2 UVMax{1.0f};
};

} // namespace slop
