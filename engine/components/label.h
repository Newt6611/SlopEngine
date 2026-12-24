#pragma once

#include "engine/renderer/text_align.h"

#include <glm/vec4.hpp>

#include <string>

namespace slop {

class Font;

struct Label {
    // The asset manager keeps the font alive while the label uses it.
    slop::Font* Font = nullptr;
    std::string Text;
    glm::vec4 Color{1.0f};
    float Scale = 1.0f;
    TextAlign Align = TextAlign::LEFT;
    bool Wrap = false;
};

} // namespace slop
