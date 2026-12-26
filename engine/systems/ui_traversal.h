#pragma once

#include <flecs.h>

#include "engine/components/control.h"

#include <algorithm>
#include <vector>

namespace slop::detail {

// Hit testing and rendering must agree on which control is on top.
template <typename Visitor> void ForEachControlInPaintOrder(flecs::world& world, Visitor&& visit) {
    std::vector<flecs::entity> pending;
    world.query_builder<>()
        .with<Control>()
        .without<Control>()
        .up(flecs::ChildOf)
        .each([&](flecs::entity root) {
            pending.push_back(root);
            while (!pending.empty()) {
                auto entity = pending.back();
                pending.pop_back();
                if (entity.has<Control>()) {
                    visit(entity, entity.get_mut<Control>());
                }

                // Reverse the push order so siblings paint in attachment order over their parent.
                const auto start = pending.size();
                entity.children([&](flecs::entity child) { pending.push_back(child); });
                std::reverse(pending.begin() + start, pending.end());
            }
        });
}

} // namespace slop::detail
