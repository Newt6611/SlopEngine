#include "engine/assets/sprite_sheet.h"

#include "engine/core/logger.h"
#include "engine/rhi/texture.h"

#include <cstddef>

namespace slop {

SpriteSheet::SpriteSheet(const Texture& texture, std::uint32_t columns, std::uint32_t rows)
    : columns_(columns), rows_(rows) {
    if (columns == 0 || rows == 0 || texture.GetWidth() % columns != 0 ||
        texture.GetHeight() % rows != 0) {
        log::Fatal("Cannot divide a {}x{} texture into a {}x{} grid of equal pixel regions",
                   texture.GetWidth(), texture.GetHeight(), columns, rows);
    }

    const auto width = texture.GetWidth() / columns;
    const auto height = texture.GetHeight() / rows;
    sprites_.reserve(static_cast<std::size_t>(columns) * rows);
    for (std::uint32_t row = 0; row < rows; ++row) {
        for (std::uint32_t column = 0; column < columns; ++column) {
            const SpriteRect rect{column * width, row * height, width, height};
            sprites_.emplace_back(texture, rect);
        }
    }
}

const Sprite& SpriteSheet::GetSprite(std::uint32_t column, std::uint32_t row) const& {
    if (column >= columns_ || row >= rows_) {
        log::Fatal("Sprite ({}, {}) is outside the {}x{} grid", column, row, columns_, rows_);
    }
    return sprites_[static_cast<std::size_t>(row) * columns_ + column];
}

} // namespace slop
