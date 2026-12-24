#include "engine/systems/ui_render_system.h"

#include "engine/components/control.h"
#include "engine/components/ui_image.h"
#include "engine/ecs/world.h"
#include "engine/renderer/canvas_2d.h"

#include <vector>

namespace slop {

void UIRenderSystem::OnUpdate(float) {
    std::vector<Entity> pending;
    GetWorld().EachEntity([&](Entity root) {
        if (root.GetParent()) {
            return;
        }
        pending.push_back(root);
        while (!pending.empty()) {
            const auto entity = pending.back();
            pending.pop_back();
            if (entity.HasComponent<Control>() && entity.HasComponent<UIImage>()) {
                const auto& rect = entity.GetComponent<Control>();
                const auto& image = entity.GetComponent<UIImage>();
                if (image.Sprite) {
                    canvas_.DrawSprite(*image.Sprite, rect.Position, rect.Size, image.Color);
                } else {
                    canvas_.FillRect(rect.Position, rect.Size, image.Color);
                }
            }

            // Reverse the push order so siblings paint in attachment order over their parent.
            const auto children = entity.GetChildren();
            pending.insert(pending.end(), children.rbegin(), children.rend());
        }
    });
}

} // namespace slop
