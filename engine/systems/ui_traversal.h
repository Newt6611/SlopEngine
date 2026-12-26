#pragma once

#include "engine/components/control.h"
#include "engine/ecs/world.h"

#include <ranges>
#include <vector>

namespace slop::detail {

// Hit testing and rendering must agree on which control is on top.
template <typename Visitor> void ForEachControlInPaintOrder(World& world, Visitor&& visit) {
    std::vector<Entity> pending;
    world.EachEntity([&](Entity root) {
        if (root.GetParent()) {
            return;
        }
        pending.push_back(root);
        while (!pending.empty()) {
            auto entity = pending.back();
            pending.pop_back();
            if (entity.HasComponent<Control>()) {
                visit(entity, entity.GetComponent<Control>());
            }

            // Reverse the push order so siblings paint in attachment order over their parent.
            const auto children = entity.GetChildren();
            pending.insert(pending.end(), std::ranges::rbegin(children),
                           std::ranges::rend(children));
        }
    });
}

} // namespace slop::detail
