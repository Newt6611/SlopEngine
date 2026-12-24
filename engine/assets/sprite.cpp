#include "engine/assets/sprite.h"

#include "engine/core/logger.h"
#include "engine/rhi/texture.h"

namespace slop {

Sprite::Sprite(const slop::Texture& texture)
    : Texture(&texture), PixelSize{texture.GetWidth(), texture.GetHeight()} {}

Sprite::Sprite(const slop::Texture& texture, SpriteRect rect)
    : Texture(&texture), PixelSize{rect.Width, rect.Height} {
    const auto width = texture.GetWidth();
    const auto height = texture.GetHeight();
    // Check the remaining space before adding unsigned pixel coordinates.
    if (rect.Width == 0 || rect.Height == 0 || rect.X >= width || rect.Y >= height ||
        rect.Width > width - rect.X || rect.Height > height - rect.Y) {
        log::Fatal("Invalid sprite region ({}, {}, {}, {}) for a {}x{} texture", rect.X, rect.Y,
                   rect.Width, rect.Height, width, height);
    }

    const glm::vec2 size{width, height};
    UVMin = glm::vec2{rect.X, rect.Y} / size;
    UVMax = glm::vec2{rect.X + rect.Width, rect.Y + rect.Height} / size;
}

} // namespace slop
