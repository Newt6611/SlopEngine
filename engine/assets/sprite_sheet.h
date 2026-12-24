#pragma once

#include "engine/assets/sprite.h"

#include <cstdint>
#include <vector>

namespace slop {

// The sheet owns the sprites and borrows one texture for the entire grid.
class SpriteSheet final {
public:
    SpriteSheet(const Texture& texture, std::uint32_t columns, std::uint32_t rows);

    // Coordinates start at the top left. Keep the sheet alive while using its sprites.
    [[nodiscard]] const Sprite& GetSprite(std::uint32_t column, std::uint32_t row) const&;
    const Sprite& GetSprite(std::uint32_t, std::uint32_t) const&& = delete;

private:
    std::uint32_t columns_;
    std::uint32_t rows_;
    std::vector<Sprite> sprites_;
};

} // namespace slop
