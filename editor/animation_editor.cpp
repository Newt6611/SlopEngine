#include "animation_editor.h"
#include "engine/serialization/animation_serializer.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <type_traits>

namespace editor {
namespace {
constexpr auto mint = IM_COL32(87, 216, 180, 255);
constexpr auto gold = IM_COL32(255, 192, 96, 255);

template <class T>
void ShowSamples(const slop::AnimationTrack<T>& track, double time, double duration) {
    const auto value = track.Sample(time);
    const auto plot = [&](const char* name, auto component) {
        ImGui::Text("%s   %.5g", name, component(value));
        std::array<float, 129> samples;
        for (std::size_t i = 0; i < samples.size(); ++i)
            samples[i] = component(track.Sample(duration * (double(i) / (samples.size() - 1))));
        ImGui::PlotLines("##samples", samples.data(), int(samples.size()), 0, nullptr, FLT_MAX,
                         FLT_MAX, {-1, 54});
        const auto min = ImGui::GetItemRectMin(), max = ImGui::GetItemRectMax();
        const float pad = ImGui::GetStyle().FramePadding.x;
        const float x =
            min.x + pad + (max.x - min.x - 2 * pad) * float(duration ? time / duration : 0);
        ImGui::GetWindowDrawList()->AddLine({x, min.y}, {x, max.y}, gold);
    };
    if constexpr (std::is_same_v<T, float>)
        plot("Value", [](float v) { return v; });
    else {
        constexpr const char* labels[] = {"X", "Y", "Z", "W"};
        for (int i = 0; i < value.length(); ++i)
            plot(labels[i], [i](const T& v) { return v[i]; });
    }
}
} // namespace

AnimationEditor::AnimationEditor(const slop::AnimationClip& clip) : clip_(clip) {
    library_.AddClip("preview", clip_);
    player_.Play("preview", loop_);
    player_.Pause();
}

void AnimationEditor::Save(const std::filesystem::path& path) const {
    slop::SaveAnimationClip(path, clip_);
}

void AnimationEditor::Scrub(double time) {
    player_.Pause();
    player_.Seek(time);
}

void AnimationEditor::Hierarchy() {
    ImGui::SeparatorText("Tracks");
    for (std::size_t i = 0; i < clip_.Tracks.size(); ++i) {
        std::visit(
            [&](const auto& track) {
                ImGui::PushID(int(i));
                if (ImGui::Selectable(track.GetPath().c_str(), i == selected_))
                    selected_ = i;
                ImGui::PopID();
            },
            clip_.Tracks[i]);
    }
}

void AnimationEditor::Inspector() {
    std::visit(
        [&](const auto& track) {
            ImGui::SeparatorText("Track");
            ImGui::TextWrapped("%s", track.GetPath().c_str());
            ShowSamples(track, player_.GetTime(), clip_.Duration);
            ImGui::SeparatorText("Keyframes");
            int id = 0;
            for (const auto& key : track.GetKeys()) {
                ImGui::PushID(id++);
                char label[64];
                std::snprintf(label, sizeof(label), "%.6g s", key.Time);
                if (ImGui::Selectable(label, player_.GetTime() == key.Time))
                    Scrub(key.Time);
                ImGui::PopID();
            }
        },
        clip_.Tracks[selected_]);
}

void AnimationEditor::Preview(slop::RenderContext&, slop::CommandBuffer&) {
    player_.Advance(ImGui::GetIO().DeltaTime);
    ImGui::BeginDisabled(clip_.Duration == 0);
    if (ImGui::Button(player_.IsPlaying() ? "Pause" : "Play", {64, 0})) {
        if (player_.IsPlaying())
            player_.Pause();
        else {
            const double time = player_.GetTime();
            player_.Play("preview", loop_);
            if (time < clip_.Duration)
                player_.Seek(time);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Stop"))
        player_.Stop();
    ImGui::SameLine();
    if (ImGui::Checkbox("Loop", &loop_) && player_.IsPlaying()) {
        const double time = player_.GetTime();
        player_.Play("preview", loop_);
        player_.Seek(time);
    }
    ImGui::EndDisabled();
    if (ImGui::GetContentRegionAvail().x > 360)
        ImGui::SameLine();
    ImGui::Text("%.3f / %.3f s", player_.GetTime(), clip_.Duration);
    ImGui::Separator();
    ImGui::TextDisabled("Drag to scrub   /   Select a track to inspect its values");
    if (ImGui::BeginChild("Timeline", {0, 0}, 0, ImGuiWindowFlags_HorizontalScrollbar))
        Timeline();
    ImGui::EndChild();
}

void AnimationEditor::Timeline() {
    const auto origin = ImGui::GetCursorScreenPos();
    const float row = ImGui::GetFrameHeight() + 10;
    const float width = std::max(340.f, ImGui::GetContentRegionAvail().x);
    const float height = row * float(clip_.Tracks.size() + 1);
    const float left = origin.x + std::min(220.f, width * .4f), right = origin.x + width - 24;
    const float span = right - left;
    const auto position = [&](double t) {
        return left + span * float(clip_.Duration ? t / clip_.Duration : 0);
    };
    ImGui::InvisibleButton("##timeline", {width, height});
    const auto mouse = ImGui::GetMousePos();
    if (ImGui::IsItemClicked() && mouse.y >= origin.y + row)
        selected_ = std::min(clip_.Tracks.size() - 1, std::size_t((mouse.y - origin.y) / row) - 1);
    if (ImGui::IsItemActive() && ImGui::GetIO().MouseClickedPos[0].x >= left - 7 &&
        (ImGui::IsItemClicked() || ImGui::IsMouseDragging(ImGuiMouseButton_Left, 1.f)))
        Scrub(clip_.Duration * std::clamp((mouse.x - left) / span, 0.f, 1.f));

    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, {origin.x + width, origin.y + height}, IM_COL32(24, 32, 44, 255),
                        4);
    const float top = origin.y + row * float(selected_ + 1);
    draw->AddRectFilled({origin.x, top}, {origin.x + width, top + row}, IM_COL32(29, 66, 70, 255));
    const int ticks = clip_.Duration ? std::max(1, int(span / 85)) : 0;
    for (int i = 0; i <= ticks; ++i) {
        const double t = ticks ? clip_.Duration * (double(i) / ticks) : 0;
        const float x = position(t);
        char text[48];
        std::snprintf(text, sizeof(text), "%.4g", t);
        draw->AddText(
            {std::min(x - 5, origin.x + width - ImGui::CalcTextSize(text).x), origin.y + 6},
            ImGui::GetColorU32(ImGuiCol_TextDisabled), text);
        draw->AddLine({x, origin.y + row - 5}, {x, origin.y + height}, IM_COL32(155, 180, 205, 60));
    }
    for (std::size_t i = 0; i < clip_.Tracks.size(); ++i) {
        const float y = origin.y + row * (float(i) + 1.5f);
        std::visit(
            [&](const auto& track) {
                const auto* path = track.GetPath().c_str();
                draw->PushClipRect({origin.x, y - row / 2}, {left - 12, y + row / 2}, true);
                draw->AddText({origin.x + 6, y - ImGui::GetFontSize() / 2},
                              ImGui::GetColorU32(ImGuiCol_Text), path);
                draw->PopClipRect();
                const bool hovered = ImGui::IsItemHovered() && std::abs(mouse.y - y) < row / 2;
                if (hovered && mouse.x < left - 10)
                    ImGui::SetTooltip("%s", path);
                draw->AddLine({position(track.GetKeys().front().Time), y},
                              {position(track.GetDuration()), y}, mint);
                for (const auto& key : track.GetKeys()) {
                    const float x = position(key.Time);
                    const bool near_key = hovered && std::abs(x - mouse.x) <= 6;
                    if (near_key && ImGui::IsItemClicked())
                        Scrub(key.Time);
                    if (near_key)
                        ImGui::SetTooltip("%.6g s", key.Time);
                    draw->AddQuadFilled({x, y - 6}, {x + 6, y}, {x, y + 6}, {x - 6, y},
                                        near_key ? gold : mint);
                }
            },
            clip_.Tracks[i]);
    }
    const float cursor = position(player_.GetTime());
    draw->AddLine({cursor, origin.y + row - 6}, {cursor, origin.y + height}, gold, 2);
    draw->AddTriangleFilled({cursor - 5, origin.y + row - 9}, {cursor + 5, origin.y + row - 9},
                            {cursor, origin.y + row - 2}, gold);
}
} // namespace editor
