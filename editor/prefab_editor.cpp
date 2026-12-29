#include "prefab_editor.h"
#include "engine/modules/modules.h"
#include "scene_editor.h"

#include <imgui.h>
#include <stdexcept>

namespace editor {
using namespace slop;

PrefabEditor::PrefabEditor(const PrefabOverrides& changes, EditorConfig config) {
    if (!config.RegisterPrefabs)
        throw std::runtime_error("Open the project before opening its prefabs.");
    world_.import<TransformModule>();
    RegisterSceneComponents(world_);
    config.RegisterComponents(world_);
    config.RegisterPrefabs(world_);
    types_ = ReflectSceneComponents(world_);
    for (auto entity : RegisteredPrefabs(world_)) {
        if (changes.Name == entity.get<PrefabSource>().Name) {
            prefab_ = entity;
            break;
        }
    }
    if (!prefab_)
        throw std::runtime_error("Unknown prefab: " + changes.Name);
    defaults_ = CaptureSceneComponents(prefab_, types_);
    ApplyPrefabOverrides(prefab_, changes, types_);
}

void PrefabEditor::Save(const std::filesystem::path& path) const {
    auto changes = CapturePrefabOverrides(prefab_, defaults_, types_);
    if (!path.parent_path().empty())
        std::filesystem::create_directories(path.parent_path());
    SavePrefabOverrides(path, changes);
}

void PrefabEditor::Hierarchy() {
    ImGui::SeparatorText("Prefab");
    ImGui::TextUnformatted(prefab_.get<PrefabSource>().Name);
}

void PrefabEditor::Inspector() {
    const auto source = prefab_.get<PrefabSource>();
    for (const auto& type : types_) {
        auto id = type.Id(world_);
        bool optional = !source.Optional || source.Optional(world_.entity(id));
        if (!prefab_.owns(id)) {
            if (optional && ImGui::Button(("+ " + type.Name).c_str())) {
                prefab_.add(id);
                if (defaults_.contains(type.Name))
                    type.Write(prefab_, defaults_.at(type.Name));
                Dirty = true;
            }
            continue;
        }
        ImGui::PushID(type.Name.c_str());
        ImGui::SeparatorText(type.Name.c_str());
        auto fields = type.Read(prefab_);
        for (auto& [name, value] : fields) {
            ImGui::PushID(name.c_str());
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * .4f);
            if (EditField(name, value)) {
                type.Write(prefab_, {{name, value}});
                Dirty = true;
            }
            if (defaults_.contains(type.Name)) {
                const auto& original = defaults_.at(type.Name).at(name);
                if (original != value) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Reset")) {
                        type.Write(prefab_, {{name, original}});
                        Dirty = true;
                    }
                }
            }
            ImGui::PopID();
        }
        if (optional && ImGui::SmallButton("Remove")) {
            prefab_.remove(id);
            Dirty = true;
        }
        ImGui::PopID();
    }
}

void PrefabEditor::Preview(RenderContext&, CommandBuffer&) {
    const auto source = prefab_.get<PrefabSource>();
    ImGui::SeparatorText(source.Name);
    ImGui::TextDisabled("%s", source.Asset);
    ImGui::Spacing();
    ImGui::TextUnformatted("Overrides");
    if (source.Validate) {
        if (const auto* error = source.Validate(prefab_)) {
            ImGui::TextWrapped("%s", error);
            return;
        }
    }
    const auto changes = CapturePrefabOverrides(prefab_, defaults_, types_);
    if (changes.Components.empty())
        ImGui::TextDisabled("Using C++ defaults");
    for (const auto& [name, fields] : changes.Components) {
        if (!fields)
            ImGui::BulletText("Removed %s", name.c_str());
        else if (!defaults_.contains(name))
            ImGui::BulletText("Added %s", name.c_str());
        else
            for (const auto& [field, value] : *fields)
                ImGui::BulletText("%s.%s", name.c_str(), field.c_str());
    }
}
} // namespace editor
