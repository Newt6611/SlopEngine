#pragma once

#include <glm/vec2.hpp>

namespace slop {

struct Control {
    // Anchor the top-left and bottom-right corners relative to the parent.
    glm::vec2 AnchorMin{0.0f};
    glm::vec2 AnchorMax{1.0f};
    glm::vec2 OffsetMin{0.0f};
    glm::vec2 OffsetMax{0.0f};

    // UILayoutSystem writes the final rectangle in logical canvas coordinates.
    glm::vec2 Position{0.0f};
    glm::vec2 Size{0.0f};
};

} // namespace slop
