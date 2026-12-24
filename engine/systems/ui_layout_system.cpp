#include "engine/systems/ui_layout_system.h"

#include "engine/components/control.h"
#include "engine/ecs/world.h"
#include "engine/renderer/canvas_2d.h"

#include <glm/common.hpp>

#include <vector>

namespace slop {

void UILayoutSystem::OnUpdate(float) {
    struct Node {
        Entity Handle;
        glm::vec2 Position;
        glm::vec2 Size;
    };
    std::vector<Node> pending;
    GetWorld().EachEntity([&](Entity root) {
        if (root.GetParent()) {
            return;
        }
        pending.push_back({root, {0, 0}, canvas_.GetLogicalSize()});
        while (!pending.empty()) {
            auto [entity, position, size] = pending.back();
            pending.pop_back();
            if (entity.HasComponent<Control>()) {
                auto& control = entity.GetComponent<Control>();
                const auto start = size * control.AnchorMin + control.OffsetMin;
                const auto end = size * control.AnchorMax + control.OffsetMax;
                position += start;
                size = glm::max(end - start, glm::vec2{0});
                control.Position = position;
                control.Size = size;
            }
            // A grouping entity passes the nearest control's rectangle through unchanged.
            for (auto child : entity.GetChildren()) {
                pending.push_back({child, position, size});
            }
        }
    });
}

} // namespace slop
