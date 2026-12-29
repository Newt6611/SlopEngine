#include "engine/systems/ui_layout_system.h"

#include "engine/assets/font.h"
#include "engine/components/control.h"
#include "engine/components/label.h"
#include "engine/components/scene_2d.h"
#include "engine/components/stack_layout.h"
#include "engine/components/ui_image.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/systems/ui_traversal.h"

#include <glm/common.hpp>

#include <algorithm>
#include <optional>
#include <vector>

namespace slop {
namespace {

glm::vec2 MeasureContent(const flecs::entity& entity, glm::vec2 pixels_per_unit) {
    glm::vec2 size{0};
    if (const auto* rect = entity.try_get<Rectangle2D>())
        size = glm::max(size, rect->Size * pixels_per_unit);
    if (entity.has<UIImage>()) {
        if (const auto* sprite = entity.get<UIImage>().Sprite) {
            size = glm::max(size, sprite->PixelSize);
        }
    }
    if (entity.has<Label>()) {
        const auto& label = entity.get<Label>();
        if (label.Font && label.Scale > 0) {
            size = glm::max(size, label.Font->MeasureText(label.Text, label.Scale));
        }
    }
    return size;
}

struct StackMetrics {
    int Axis;
    float Padding;
    float Spacing;
    glm::vec2 Content{0};
    int Count = 0;
};

StackMetrics MeasureStack(const flecs::entity& entity, const StackLayout& stack) {
    const int axis = stack.Direction == LayoutDirection::HORIZONTAL ? 0 : 1;
    StackMetrics metrics{axis, std::max(0.0f, stack.Padding), std::max(0.0f, stack.Spacing)};
    entity.children([&](flecs::entity child) {
        if (!child.has<Control>()) {
            return;
        }
        const auto& control = child.get<Control>();
        auto size = control.DesiredSize;
        size[axis] += std::max(0.f, control.MarginBefore);
        metrics.Content[axis] += size[axis];
        metrics.Content[1 - axis] = std::max(metrics.Content[1 - axis], size[1 - axis]);
        ++metrics.Count;
    });
    return metrics;
}

void ArrangeStack(const flecs::entity& entity, const Control& parent, const StackMetrics& stack) {
    if (!stack.Count) {
        return;
    }
    const int axis = stack.Axis;
    const auto inner = glm::max(parent.Size - 2 * stack.Padding, glm::vec2{0});
    const float available = std::max(0.0f, inner[axis] - stack.Spacing * (stack.Count - 1));
    const float desired = stack.Content[axis];
    // Share extra space equally. If space is tight, shrink in proportion to desired size.
    const float extra = std::max(0.0f, available - desired) / stack.Count;
    const float shrink = desired > available ? available / desired : 1.0f;
    auto position = parent.Position + stack.Padding;
    entity.children([&](flecs::entity child) {
        if (!child.has<Control>()) {
            return;
        }
        auto& rect = child.get_mut<Control>();
        position[axis] += std::max(0.f, rect.MarginBefore) * shrink;
        rect.Position = position;
        rect.Size = inner;
        rect.Size[axis] = rect.DesiredSize[axis] * shrink + extra;
        position[axis] += rect.Size[axis] + stack.Spacing;
    });
}

} // namespace

void UILayoutSystem::Update(flecs::world& world) {
    Arrange(world, canvas_.GetLogicalSize());
}

void UILayoutSystem::Arrange(flecs::world& world, glm::vec2 canvas_size) {
    glm::vec2 pixels_per_unit{1};
    world.each([&](const Camera2D& camera) {
        if (camera.Size.x > 0 && camera.Size.y > 0)
            pixels_per_unit = canvas_size / camera.Size;
    });
    struct Node {
        flecs::entity Handle;
        Control& Rect;
        const Control* Parent;
        bool Managed;
        std::optional<StackMetrics> Stack;
    };
    std::vector<Node> nodes;
    detail::ForEachControlInPaintOrder(world, [&](flecs::entity entity, Control& rect) {
        auto parent = entity.parent();
        const bool managed = parent && parent.has<Control>() && parent.has<StackLayout>();
        while (parent && !parent.has<Control>()) {
            parent = parent.parent();
        }
        nodes.push_back({entity, rect, parent ? &parent.get<Control>() : nullptr, managed, {}});
    });

    // Measure children first so nested stacks can report their natural size.
    for (auto it = nodes.rbegin(); it != nodes.rend(); ++it) {
        auto& node = *it;
        node.Rect.DesiredSize = MeasureContent(node.Handle, pixels_per_unit);
        if (node.Handle.has<StackLayout>()) {
            node.Stack = MeasureStack(node.Handle, node.Handle.get<StackLayout>());
            auto size = node.Stack->Content + 2 * node.Stack->Padding;
            size[node.Stack->Axis] += node.Stack->Spacing * std::max(0, node.Stack->Count - 1);
            node.Rect.DesiredSize = glm::max(node.Rect.DesiredSize, size);
        }
    }

    // Arrange parents first. Stacked children already received their rectangle from the parent.
    for (auto& node : nodes) {
        auto& rect = node.Rect;
        if (!node.Managed) {
            const auto position = node.Parent ? node.Parent->Position : glm::vec2{0};
            const auto size = node.Parent ? node.Parent->Size : canvas_size;
            const auto start = size * rect.AnchorMin + rect.OffsetMin;
            const auto end = size * rect.AnchorMax + rect.OffsetMax;
            rect.Position = position + start;
            rect.Size = glm::max(end - start, glm::vec2{0});
        }
        if (node.Stack) {
            ArrangeStack(node.Handle, rect, *node.Stack);
        }
    }
}

} // namespace slop
