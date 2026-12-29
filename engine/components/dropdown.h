#pragma once

#include "engine/components/control.h"

#include <glm/vec4.hpp>
#include <string>
#include <vector>

namespace slop {

struct Sprite;

// Attach to a Button. The application supplies localized options in display order.
struct Dropdown {
    float RowHeight = 20;
    float Gap = 2;
    float Padding = 8;
    bool OpenAbove = false;
    glm::vec4 Background{.1f, .1f, .1f, 1};
    glm::vec4 Border{.3f, .3f, .3f, 1};
    glm::vec4 Highlight{.2f, .2f, .2f, 1};
    glm::vec4 Accent{1};

    std::vector<std::string> Options;
    const Sprite* Check = nullptr;
    int Selected = -1;
    bool Open = false;
    bool Changed = false;
    bool Confirmed = false;
    int Hovered = -1;
    int Focused = -1;

    [[nodiscard]] glm::vec2 RowPosition(const Control& control, int index) const {
        const float start =
            OpenAbove ? -Gap - RowHeight * float(Options.size()) : control.Size.y + Gap;
        return control.Position + glm::vec2(0, start + RowHeight * index);
    }

    void SetOpen(bool open) {
        Open = open && !Options.empty() && RowHeight > 0;
        Hovered = Focused = -1;
        pressed_ = -1;
    }

private:
    friend class UIInputSystem;
    int pressed_ = -1;
};

} // namespace slop
