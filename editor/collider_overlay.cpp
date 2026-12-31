#include "scene_editor.h"

#include "engine/assets/scene.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/physics/physics_debug_draw_3d.h"

#include <array>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace editor {
namespace {

ImU32 Color(slop::BodyType type, bool trigger) {
    if (trigger)
        return IM_COL32(255, 122, 202, 230);
    if (type == slop::BodyType::STATIC)
        return IM_COL32(103, 193, 255, 215);
    if (type == slop::BodyType::KINEMATIC)
        return IM_COL32(255, 205, 76, 235);
    return IM_COL32(99, 255, 157, 220);
}

// Clip before dividing by w so lines crossing the camera never flip across the viewport.
bool Clip(glm::vec4& a, glm::vec4& b) {
    constexpr glm::vec4 planes[]{
        {1, 0, 0, 1}, {-1, 0, 0, 1}, {0, 1, 0, 1}, {0, -1, 0, 1}, {0, 0, 1, 0}, {0, 0, -1, 1},
    };
    for (const auto& plane : planes) {
        const float da = glm::dot(plane, a);
        const float db = glm::dot(plane, b);
        if (da < 0 && db < 0)
            return false;
        if ((da < 0) != (db < 0)) {
            const auto intersection = glm::mix(a, b, da / (da - db));
            (da < 0 ? a : b) = intersection;
        }
    }
    return a.w > 0 && b.w > 0;
}

} // namespace

void SceneEditor::DrawColliders() {
    const auto origin = ImGui::GetItemRectMin();
    const auto size = ImGui::GetItemRectSize();
    auto* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(origin, ImGui::GetItemRectMax(), true);
    auto screen = [&](glm::vec4 p) {
        return ImVec2{origin.x + (.5f + .5f * p.x / p.w) * size.x,
                      origin.y + (.5f - .5f * p.y / p.w) * size.y};
    };

    auto& world = runtime_ ? runtime_->World : world_;
    world.each([&](flecs::entity entity, const slop::RigidBody3D& body) {
        if (!slop::IsSceneVisible(entity))
            return;
        const auto shape = slop::GetDebugCollider3D(entity);
        if (!shape)
            return;
        const auto color = Color(body.Type, shape->Trigger);
        const auto mvp = forward_->GetViewProjection() * shape->Model;
        auto line = [&](glm::vec4 a, glm::vec4 b) {
            if (Clip(a, b))
                draw->AddLine(screen(a), screen(b), color, 1.5f);
        };
        auto arc = [&](glm::vec4 center, glm::vec4 u, glm::vec4 v, int segments) {
            auto previous = center + u;
            for (int i = 1; i <= segments; ++i) {
                const float angle = glm::two_pi<float>() * i / 40;
                const auto next = center + u * std::cos(angle) + v * std::sin(angle);
                line(previous, next);
                previous = next;
            }
        };
        if (shape->Shape == slop::ColliderShape3D::CAPSULE) {
            // Keep both caps round even when the cylinder is stretched.
            const float ratio = glm::length(shape->Model[0]) / glm::length(shape->Model[1]);
            const auto cap = mvp[1] * ratio;
            const auto half = mvp[1] - cap;
            for (float sign : {-1.f, 1.f}) {
                const auto center = mvp[3] + sign * half;
                arc(center, mvp[0], mvp[2], 40);
                for (int axis : {0, 2}) {
                    arc(center, mvp[axis], sign * cap, 20);
                    const auto side = mvp[3] + sign * mvp[axis];
                    line(side - half, side + half);
                }
            }
        } else if (shape->Shape == slop::ColliderShape3D::SPHERE) {
            for (int axis = 0; axis < 3; ++axis)
                arc(mvp[3], mvp[axis], mvp[(axis + 1) % 3], 40);
        } else {
            std::array<glm::vec4, 8> corners;
            for (int i = 0; i < 8; ++i) {
                corners[i] =
                    mvp * glm::vec4{(i & 1) ? 1 : -1, (i & 2) ? 1 : -1, (i & 4) ? 1 : -1, 1};
                for (int bit : {1, 2, 4})
                    if (i & bit)
                        line(corners[i ^ bit], corners[i]);
            }
        }
    });
    draw->PopClipRect();
}
} // namespace editor
