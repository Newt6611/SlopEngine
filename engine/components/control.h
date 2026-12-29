#pragma once

#include <glm/vec2.hpp>

namespace slop {

struct Control {
    // Anchor the top-left and bottom-right corners relative to the parent.
    glm::vec2 AnchorMin{0.0f};
    glm::vec2 AnchorMax{1.0f};
    glm::vec2 OffsetMin{0.0f};
    glm::vec2 OffsetMax{0.0f};

    // Additional space before this item along its parent's stack axis.
    float MarginBefore = 0;

    // UILayoutSystem measures content before assigning the final canvas rectangle.
    glm::vec2 DesiredSize{0.0f};
    glm::vec2 Position{0.0f};
    glm::vec2 Size{0.0f};
};

} // namespace slop
