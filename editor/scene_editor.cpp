#include "scene_editor.h"

#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <unordered_map>

namespace editor {
using namespace slop;
namespace {
struct Identity {
    std::string Id, Name;
};
} // namespace

SceneEditor::SceneEditor(const SceneDefinition& scene) : name_(scene.Name) {
    world_.import<TransformModule>();
    std::unordered_map<std::string, flecs::entity> ids;
    for (const auto& node : scene.Entities) {
        auto e = world_.entity();
        e.set<Identity>({node.Id, node.Name}).set<Transform>(node.Local);
        ids.emplace(node.Id, e);
        entities_.push_back(e);
    }
    for (const auto& node : scene.Entities)
        if (!node.Parent.empty())
            SetParent(ids.at(node.Id), ids.at(node.Parent));
}

void SceneEditor::Save(const std::filesystem::path& path) const {
    SceneDefinition scene{name_, {}};
    for (auto e : entities_) {
        const auto& id = e.get<Identity>();
        const auto parent = e.parent();
        scene.Entities.push_back(
            {id.Id, id.Name, parent ? parent.get<Identity>().Id : "", e.get<Transform>()});
    }
    SaveScene(path, scene);
}

void SceneEditor::Tree(flecs::entity e) {
    const auto children = GetChildren(e);
    auto flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth |
                 ImGuiTreeNodeFlags_DefaultOpen;
    if (children.empty())
        flags |= ImGuiTreeNodeFlags_Leaf;
    if (selected_ == e)
        flags |= ImGuiTreeNodeFlags_Selected;
    const auto& id = e.get<Identity>();
    bool open = ImGui::TreeNodeEx(id.Id.c_str(), flags, "%s",
                                  id.Name.empty() ? "(unnamed)" : id.Name.c_str());
    if (ImGui::IsItemClicked())
        selected_ = e;
    if (open) {
        for (auto child : children)
            Tree(child);
        ImGui::TreePop();
    }
}

void SceneEditor::Hierarchy() {
    bool add = ImGui::Button("+ Entity");
    ImGui::SameLine();
    ImGui::BeginDisabled(!selected_);
    bool child = ImGui::Button("+ Child");
    ImGui::EndDisabled();
    if (add || child) {
        std::string id;
        do {
            id = "entity-" + std::to_string(next_id_++);
        } while (std::ranges::any_of(entities_,
                                     [&](flecs::entity e) { return e.get<Identity>().Id == id; }));
        auto e = child ? AddChild(selected_) : world_.entity();
        e.set<Identity>({id, "Entity " + std::to_string(next_id_ - 1)}).add<Transform>();
        entities_.push_back(e);
        selected_ = e;
        Dirty = true;
    }
    ImGui::Separator();
    if (ImGui::Selectable(name_.empty() ? "(untitled)" : name_.c_str(), !selected_))
        selected_ = {};
    for (auto e : entities_)
        if (!e.parent())
            Tree(e);
}

void SceneEditor::Inspector() {
    if (!selected_) {
        ImGui::SeparatorText("Scene");
        Dirty |= ImGui::InputText("Name", &name_);
        ImGui::TextDisabled("%zu entities", entities_.size());
        return;
    }
    ImGui::PushID(int(selected_.id()));
    auto& identity = selected_.get_mut<Identity>();
    Dirty |= ImGui::InputText("Name", &identity.Name);
    ImGui::SeparatorText("Local Transform");
    auto& t = selected_.get_mut<Transform>();
    bool changed = ImGui::DragFloat3("Position", &t.Position.x, .02f);
    auto angles = glm::degrees(glm::eulerAngles(t.Rotation));
    if (ImGui::DragFloat3("Rotation", &angles.x, .5f, 0, 0, "%.1f")) {
        t.Rotation = glm::quat(glm::radians(angles));
        changed = true;
    }
    changed |= ImGui::DragFloat3("Scale", &t.Scale.x, .01f);
    if (changed) {
        selected_.modified<Transform>();
        Dirty = true;
    }
    ImGui::PopID();
}

void SceneEditor::Preview(RenderContext&, CommandBuffer&) {
    RunFrame(world_, 0);
    ImGui::TextDisabled("Isometric  /  Transform guides");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    ImGui::SliderFloat("Zoom", &zoom_, 10, 150, "%.0f");
    const auto start = ImGui::GetCursorScreenPos(), size = ImGui::GetContentRegionAvail();
    if (size.x <= 0 || size.y <= 0)
        return;
    auto* draw = ImGui::GetWindowDrawList();
    const ImVec2 end{start.x + size.x, start.y + size.y};
    draw->PushClipRect(start, end, true);
    draw->AddRectFilled(start, end, IM_COL32(3, 5, 9, 255));
    auto project = [&](glm::vec3 p) {
        return ImVec2{start.x + size.x * .5f + (p.x - p.z) * .7071f * zoom_,
                      start.y + size.y * .5f + ((p.x + p.z) * .4082f - p.y * .8165f) * zoom_};
    };
    for (int i = -20; i <= 20; ++i) {
        auto color = i == 0 ? IM_COL32(44, 85, 100, 190) : IM_COL32(27, 38, 54, 52);
        draw->AddLine(project({i, 0, -20}), project({i, 0, 20}), color);
        draw->AddLine(project({-20, 0, i}), project({20, 0, i}), color);
    }
    for (auto e : entities_) {
        const auto& matrix = e.get<Transform>().WorldMatrix;
        auto corner = [&](int n) {
            return project(matrix * glm::vec4{(n & 1) ? .5f : -.5f, (n & 2) ? .5f : -.5f,
                                              (n & 4) ? .5f : -.5f, 1});
        };
        const auto color =
            e == selected_ ? IM_COL32(76, 238, 177, 255) : IM_COL32(166, 184, 210, 255);
        for (int i = 0; i < 8; ++i)
            for (int bit : {1, 2, 4})
                if (!(i & bit))
                    draw->AddLine(corner(i), corner(i | bit), color, 1.6f);
        const auto center = project(matrix[3]);
        const auto& name = e.get<Identity>().Name;
        const ImVec2 label{center.x + zoom_ * .71f + 8, center.y - ImGui::GetFontSize() * .5f};
        draw->AddText(label, color, name.c_str());
    }
    if (entities_.empty())
        draw->AddText({start.x + 14, start.y + 14}, IM_COL32_WHITE,
                      "Use + Entity in Hierarchy to start.");
    draw->PopClipRect();
    ImGui::Dummy(size);
}
} // namespace editor
