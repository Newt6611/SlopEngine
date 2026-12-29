#include "animation_editor.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"

#include <imgui.h>

#include <algorithm>

namespace editor {
namespace {
using namespace slop;

const std::string& TrackPath(const AnimationClip::Track& track) {
    return std::visit([](const auto& value) -> const std::string& { return value.GetPath(); },
                      track);
}

bool Overlaps(const AnimationClip& clip, const std::string& path) {
    // An entire vector and one of its channels would write the same field.
    return std::ranges::any_of(clip.Tracks, [&](const auto& track) {
        const auto& other = TrackPath(track);
        return path == other || path.starts_with(other + ".") || other.starts_with(path + ".");
    });
}

template <class Component>
void Properties(flecs::entity target, const std::string& prefix, const AnimationClip& clip,
                double time, std::optional<AnimationClip::Track>& added) {
    auto world = target.world();
    const auto type = world.id<Component>();
    const auto* name = ecs_get_name(world, type);
    ImGui::SeparatorText(name);
    const Component defaults{};
    const auto* component = target.try_get<Component>();
    const auto* data = reinterpret_cast<const std::byte*>(component ? component : &defaults);

    auto button = [&]<class T>(const char* label, const std::string& path, const T& value) {
        ImGui::BeginDisabled(Overlaps(clip, path));
        if (ImGui::Button(label))
            added = AnimationTrack<T>(path, {{time, value}});
        ImGui::EndDisabled();
    };

    for (int i = 0; const auto* member = ecs_struct_get_nth_member(world, type, i); ++i) {
        if (member->count > 1)
            continue;
        const std::string path = prefix + name + "." + member->name;
        ImGui::PushID(path.c_str());
        auto property = [&](auto sample) {
            using T = decltype(sample);
            if (member->type != world.id<T>())
                return;
            const auto& value = *reinterpret_cast<const T*>(data + member->offset);
            button(member->name, path, value);
            // Rotation uses normalized quaternion keys and spherical interpolation.
            if constexpr (!std::is_same_v<T, glm::quat> && !std::is_same_v<T, float>) {
                for (int j = 0;
                     const auto* axis = ecs_struct_get_nth_member(world, member->type, j); ++j) {
                    if (axis->type != world.id<float>())
                        continue;
                    ImGui::SameLine();
                    button(axis->name, path + "." + axis->name, value[j]);
                }
            }
        };
        property(float{});
        property(glm::vec2{});
        property(glm::vec3{});
        property(glm::vec4{});
        property(glm::quat{});
        ImGui::PopID();
    }
}
} // namespace

void AnimationEditor::TrackControls() {
    if (ImGui::Button("Add track")) {
        Player().Pause();
        const auto& path = TrackPath(clip_->Tracks[selected_]);
        target_path_ = path.substr(0, path.rfind('/') + 1);
        if (!targets_.contains(target_path_))
            target_path_.clear();
        ImGui::OpenPopup("Add track");
    }
    if (ImGui::BeginPopup("Add track")) {
        const auto label = [](const std::string& path) {
            return path.empty() ? "(Root)" : path.c_str();
        };
        ImGui::SetNextItemWidth(200);
        if (ImGui::BeginCombo("Target", label(target_path_))) {
            for (const auto& [path, entity] : targets_)
                if (ImGui::Selectable(label(path), path == target_path_))
                    target_path_ = path;
            ImGui::EndCombo();
        }
        const auto target = targets_.at(target_path_);
        const auto time = Player().GetTime();
        std::optional<slop::AnimationClip::Track> added;
        Properties<slop::Transform>(target, target_path_, *clip_, time, added);
        Properties<slop::SpriteRenderer>(target, target_path_, *clip_, time, added);
        ImGui::TextDisabled("Dimmed fields already have a track.");
        if (added) {
            auto tracks = clip_->Tracks;
            selected_ = tracks.size();
            tracks.push_back(std::move(*added));
            SetTracks(std::move(tracks), time);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(clip_->Tracks.size() == 1);
    if (ImGui::Button("Remove"))
        ImGui::OpenPopup("Remove track");
    ImGui::EndDisabled();
    if (ImGui::BeginPopupModal("Remove track", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("Delete %s and all its keys?", TrackPath(clip_->Tracks[selected_]).c_str());
        if (ImGui::Button("Delete track")) {
            auto tracks = clip_->Tracks;
            tracks.erase(tracks.begin() + selected_);
            selected_ = std::min(selected_, tracks.size() - 1);
            SetTracks(std::move(tracks), Player().GetTime());
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}
} // namespace editor
