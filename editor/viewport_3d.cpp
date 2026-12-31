#include "scene_editor.h"

#include "engine/assets/scene.h"
#include "engine/camera/camera.h"

#include <ImGuizmo.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <cmath>

namespace editor {

bool SceneEditor::Gizmo3D(const slop::Camera& camera) {
    GizmoShortcuts();
    const auto start = ImGui::GetItemRectMin();
    const auto end = ImGui::GetItemRectMax();
    auto* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(start, end, true);
    const char* label = tool_ == GizmoTool::TRANSLATE ? "[W] Translate"
                        : tool_ == GizmoTool::ROTATE  ? "[R] Rotate"
                                                      : "[S] Scale";
    draw->AddText({start.x + 10, start.y + 10}, IM_COL32(71, 234, 183, 255), label);
    if (!selected_ || !slop::IsSceneVisible(selected_)) {
        draw->PopClipRect();
        return false;
    }

    const auto before = selected_.get<slop::Transform>();
    const auto view = camera.GetViewMatrix();
    const auto projection = camera.GetProjectionMatrix();
    const auto operation = tool_ == GizmoTool::TRANSLATE ? ImGuizmo::TRANSLATE
                           : tool_ == GizmoTool::ROTATE  ? ImGuizmo::ROTATE
                                                         : ImGuizmo::SCALE;
    // Orient local handles without inheriting shear or flipping negative scales.
    auto model = glm::mat4_cast(before.WorldRotation);
    model[3] = before.WorldMatrix[3];
    if (tool_ == GizmoTool::SCALE)
        model = glm::scale(model, glm::max(glm::abs(before.Scale), glm::vec3(.001f)));

    ImGuizmo::SetDrawlist(draw);
    ImGuizmo::SetRect(start.x, start.y, end.x - start.x, end.y - start.y);
    ImGuizmo::SetOrthographic(false);
    const auto mode = tool_ == GizmoTool::TRANSLATE ? ImGuizmo::WORLD : ImGuizmo::LOCAL;
    if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(projection), operation, mode,
                             glm::value_ptr(model))) {
        const auto parent = selected_.parent();
        const auto* basis = parent ? parent.try_get<slop::Transform>() : nullptr;
        auto& local = selected_.get_mut<slop::Transform>();
        if (tool_ == GizmoTool::TRANSLATE) {
            if (!basis)
                local.Position = glm::vec3(model[3]);
            else if (std::abs(glm::determinant(glm::mat3(basis->WorldMatrix))) > 1e-8f)
                local.Position = glm::vec3(glm::inverse(basis->WorldMatrix) * model[3]);
        } else if (tool_ == GizmoTool::ROTATE) {
            const auto rotation = glm::quat_cast(model);
            local.Rotation =
                glm::normalize(basis ? glm::inverse(basis->WorldRotation) * rotation : rotation);
        } else {
            for (int i = 0; i < 3; ++i)
                local.Scale[i] = std::copysign(glm::length(glm::vec3(model[i])), before.Scale[i]);
        }
        TransformChanged(selected_, before);
    }
    draw->PopClipRect();
    if (!ImGuizmo::IsUsing())
        return false;
    CancelPick();
    return true;
}

} // namespace editor
