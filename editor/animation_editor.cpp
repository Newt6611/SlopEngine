#include "animation_editor.h"
#include "engine/modules/modules.h"
#include "engine/serialization/animation_serializer.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <format>
#include <type_traits>

namespace editor {
namespace {
using slop::AnimationClip;

constexpr auto mint = IM_COL32(87, 216, 180, 255);
constexpr auto violet = IM_COL32(194, 162, 255, 255);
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

template <class T> bool EditValue(T& value) {
    if constexpr (std::is_same_v<T, float>)
        return ImGui::DragFloat("Value", &value, .01f) && std::isfinite(value);
    else {
        bool changed = false;
        for (int i = 0; i < value.length(); ++i) {
            const char* labels[] = {"X", "Y", "Z", "W"};
            changed |= ImGui::DragFloat(labels[i], &value[i], .01f);
            if (!std::isfinite(value[i]))
                return false;
        }
        if constexpr (std::is_same_v<T, glm::quat>) {
            if (changed && (!std::isfinite(glm::length(value)) || glm::length(value) == 0)) {
                ImGui::TextDisabled("Rotation must be nonzero.");
                return false;
            }
        }
        return changed;
    }
}

template <class T>
bool CanMove(const std::vector<slop::Keyframe<T>>& keys, std::size_t index, double time) {
    return std::isfinite(time) && time >= 0 && (index == 0 || keys[index - 1].Time < time) &&
           (index + 1 == keys.size() || time < keys[index + 1].Time);
}

template <class T>
std::optional<AnimationClip::Track> EditKey(const slop::AnimationTrack<T>& track, double& time) {
    using Key = slop::Keyframe<T>;
    const auto& keys = track.GetKeys();
    const auto it = std::ranges::lower_bound(keys, time, {}, &Key::Time);
    const auto index = std::size_t(it - keys.begin());
    const bool on_key = it != keys.end() && it->Time == time;
    if (ImGui::Button(on_key ? "Append key (+0.1s)" : "Add key here")) {
        auto next = keys;
        if (on_key) {
            time = keys.back().Time + .1;
            if (time <= keys.back().Time)
                return {};
            next.push_back(keys.back());
            next.back().Time = time;
        } else {
            Key key{time, track.Sample(time)};
            if (index > 0) {
                key.Mode = keys[index - 1].Mode;
                key.Curve = keys[index - 1].Curve;
            }
            next.insert(next.begin() + index, key);
        }
        return slop::AnimationTrack<T>(track.GetPath(), std::move(next));
    }
    if (!on_key)
        return {};
    ImGui::PushID(int(index));
    auto key = *it;
    bool changed = ImGui::InputDouble("Seconds", &key.Time, 0, 0, "%.9g",
                                      ImGuiInputTextFlags_EnterReturnsTrue);
    if (!changed || !CanMove(keys, index, key.Time) || key.Time == time) {
        key.Time = time;
        changed = false;
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Press Enter. Keep the key between its neighbors.");
    auto value = key.Value;
    if (EditValue(value)) {
        key.Value = value;
        changed = true;
    }
    if (index + 1 < keys.size()) {
        ImGui::TextDisabled("To next key");
        int mode = int(key.Mode);
        if (ImGui::Combo("Mode", &mode, "Step\0Linear\0")) {
            key.Mode = slop::Interpolation(mode);
            changed = true;
        }
        if (key.Mode == slop::Interpolation::LINEAR) {
            int curve = int(key.Curve);
            if (ImGui::Combo("Easing", &curve,
                             "Linear\0In Quad\0Out Quad\0In Out Quad\0In Cubic\0Out Cubic\0In Out "
                             "Cubic\0In Sine\0Out Sine\0In Out Sine\0Smoothstep\0")) {
                key.Curve = slop::Easing(curve);
                changed = true;
            }
        }
    }
    ImGui::BeginDisabled(keys.size() == 1);
    const bool remove = ImGui::Button("Delete key");
    ImGui::EndDisabled();
    ImGui::PopID();
    if (!changed && !remove)
        return {};
    auto next = keys;
    if (remove) {
        next.erase(next.begin() + index);
        time = next[std::min(index, next.size() - 1)].Time;
    } else {
        next[index] = key;
        time = key.Time;
    }
    return slop::AnimationTrack<T>(track.GetPath(), std::move(next));
}
} // namespace

AnimationEditor::AnimationEditor(const slop::AnimationClip& clip, slop::GameModule config)
    : clip_(clip) {
    world_.import<slop::AnimationModule>();
    if (config.RegisterComponents)
        config.RegisterComponents(world_);
    library_.AddClip("preview", *clip_);
    BuildPreview();
    Player().Play("preview", loop_);
    Player().Pause();
}

void AnimationEditor::Save(const std::filesystem::path& path) const {
    slop::SaveAnimationClip(path, *clip_, image_path_);
}

void AnimationEditor::Scrub(double time) {
    Player().Pause();
    Player().Seek(time);
}

void AnimationEditor::SelectEvents(double time) {
    event_time_ = time;
    Scrub(time);
}

void AnimationEditor::Hierarchy() {
    ImGui::SeparatorText("Tracks");
    ImGui::BeginDisabled(event_time_.has_value());
    TrackControls();
    ImGui::EndDisabled();
    for (std::size_t i = 0; i < clip_->Tracks.size(); ++i) {
        std::visit(
            [&](const auto& track) {
                ImGui::PushID(int(i));
                if (ImGui::Selectable(track.GetPath().c_str(), !event_time_ && i == selected_)) {
                    event_time_.reset();
                    selected_ = i;
                }
                ImGui::PopID();
            },
            clip_->Tracks[i]);
    }
    if (!clip_->Events.empty()) {
        ImGui::SeparatorText("Events");
        for (const auto& event : clip_->Events) {
            ImGui::PushID(&event);
            const auto label = std::format("{:.6g} s   {}", event.Time, event.Type);
            if (ImGui::Selectable(label.c_str(), event_time_ == event.Time))
                SelectEvents(event.Time);
            ImGui::PopID();
        }
    }
}

void AnimationEditor::ReplaceTrack(AnimationClip::Track track, double time) {
    // Runtime clips are immutable. Replace the preview only after the track visitor returns.
    auto tracks = clip_->Tracks;
    tracks[selected_] = std::move(track);
    SetTracks(std::move(tracks), time);
}

void AnimationEditor::SetTracks(std::vector<AnimationClip::Track> tracks, double time) {
    const bool rebuild = tracks.size() != clip_->Tracks.size();
    clip_.emplace(std::move(tracks), std::vector(clip_->Events));
    if (rebuild) {
        root_.destruct();
        BuildPreview();
    }
    Player().Play("preview", loop_);
    Scrub(time);
    Dirty = true;
}

void AnimationEditor::MoveKey(double time) {
    if (time == Player().GetTime())
        return;
    auto edited = std::visit(
        [&]<class T>(const slop::AnimationTrack<T>& track) -> std::optional<AnimationClip::Track> {
            const auto& keys = track.GetKeys();
            const auto it = std::ranges::find(keys, Player().GetTime(), &slop::Keyframe<T>::Time);
            const auto index = std::size_t(it - keys.begin());
            if (it == keys.end() || !CanMove(keys, index, time))
                return {};
            auto next = keys;
            next[index].Time = time;
            return slop::AnimationTrack<T>(track.GetPath(), std::move(next));
        },
        clip_->Tracks[selected_]);
    if (edited)
        ReplaceTrack(std::move(*edited), time);
}

void AnimationEditor::Inspector() {
    if (event_time_) {
        ImGui::SeparatorText("Animation events");
        ImGui::TextDisabled("%.6g s   /   Read-only", *event_time_);
        for (const auto& event : clip_->Events) {
            if (event.Time != *event_time_)
                continue;
            ImGui::Separator();
            ImGui::TextWrapped("%s", event.Type.c_str());
            ImGui::TextWrapped("Target: %s", event.Target.empty() ? "(Root)" : event.Target.c_str());
            for (const auto& [field, value] : event.Data)
                ImGui::TextWrapped("%s: %s", field.c_str(), value.c_str());
        }
        return;
    }
    double time = Player().GetTime();
    ImGui::PushID(int(selected_));
    auto edited = std::visit(
        [&](const auto& track) {
            ImGui::SeparatorText("Track");
            ImGui::TextWrapped("%s", track.GetPath().c_str());
            ImGui::BeginDisabled(Player().IsPlaying());
            auto edit = EditKey(track, time);
            ImGui::EndDisabled();
            ImGui::SeparatorText("Preview");
            ShowSamples(track, Player().GetTime(), clip_->Duration);
            ImGui::SeparatorText("Keyframes");
            int id = 0;
            for (const auto& key : track.GetKeys()) {
                ImGui::PushID(id++);
                char label[64];
                std::snprintf(label, sizeof(label), "%.6g s", key.Time);
                if (ImGui::Selectable(label, Player().GetTime() == key.Time))
                    Scrub(key.Time);
                ImGui::PopID();
            }
            return edit;
        },
        clip_->Tracks[selected_]);
    ImGui::PopID();
    if (edited)
        ReplaceTrack(std::move(*edited), time);
}

void AnimationEditor::Preview(slop::RenderContext& context, slop::CommandBuffer& commands) {
    // Advance before drawing the playhead. Scrubbing can change the pose again this frame.
    UpdatePreview(ImGui::GetIO().DeltaTime);
    const double sampled_time = Player().GetTime();
    ImGui::BeginDisabled(clip_->Duration == 0);
    if (ImGui::Button(Player().IsPlaying() ? "Pause" : "Play", {64, 0})) {
        if (Player().IsPlaying())
            Player().Pause();
        else {
            const double time = Player().GetTime();
            Player().Play("preview", loop_);
            if (time < clip_->Duration)
                Player().Seek(time);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Stop"))
        Player().Stop();
    ImGui::SameLine();
    if (ImGui::Checkbox("Loop", &loop_) && Player().IsPlaying()) {
        const double time = Player().GetTime();
        Player().Play("preview", loop_);
        Player().Seek(time);
    }
    ImGui::EndDisabled();
    if (ImGui::GetContentRegionAvail().x > 360)
        ImGui::SameLine();
    ImGui::Text("%.3f / %.3f s", Player().GetTime(), clip_->Duration);
    ImGui::Separator();
    ImGui::TextDisabled("Drag a diamond to move it   /   Drag empty space to scrub");
    const float height =
        std::min((ImGui::GetFrameHeight() + 10) * float(clip_->Tracks.size() + FirstTrackRow()) + 1,
                 std::max(84.f, ImGui::GetContentRegionAvail().y * .45f));
    if (ImGui::BeginChild("Timeline", {0, height}, 0, ImGuiWindowFlags_HorizontalScrollbar))
        Timeline();
    ImGui::EndChild();
    if (Player().GetTime() != sampled_time)
        UpdatePreview(0.f);
    DrawPreview(context, commands);
}

void AnimationEditor::Timeline() {
    const auto origin = ImGui::GetCursorScreenPos();
    const float row = ImGui::GetFrameHeight() + 10;
    const float width = std::max(340.f, ImGui::GetContentRegionAvail().x);
    const float height = row * float(clip_->Tracks.size() + FirstTrackRow());
    const float left = origin.x + std::min(220.f, width * .4f), right = origin.x + width - 24;
    const float span = right - left;
    ImGui::InvisibleButton("##timeline", {width, height});
    const auto mouse = ImGui::GetMousePos();
    if (!ImGui::IsItemActive())
        drag_duration_.reset();
    const double duration = drag_duration_.value_or(clip_->Duration);
    const auto position = [&](double t) {
        return left + span * float(duration ? t / duration : 0);
    };
    const float tracks_top = origin.y + row * float(FirstTrackRow());
    std::optional<double> hovered_event;
    if (ImGui::IsItemHovered() && mouse.y >= origin.y + row && mouse.y < tracks_top) {
        float distance = 8;
        for (const auto& event : clip_->Events) {
            const float dx = std::abs(position(event.Time) - mouse.x);
            if (dx < distance) {
                distance = dx;
                hovered_event = event.Time;
            }
        }
    }
    if (ImGui::IsItemClicked()) {
        event_time_.reset();
        if (hovered_event)
            SelectEvents(*hovered_event);
    }
    if (ImGui::IsItemClicked() && mouse.y >= tracks_top) {
        selected_ = std::min(clip_->Tracks.size() - 1, std::size_t((mouse.y - tracks_top) / row));
        std::visit(
            [&](const auto& track) {
                float distance = 7;
                for (const auto& key : track.GetKeys()) {
                    const float dx = std::abs(position(key.Time) - mouse.x);
                    if (dx < distance) {
                        distance = dx;
                        drag_duration_ = duration;
                        Scrub(key.Time);
                    }
                }
            },
            clip_->Tracks[selected_]);
    }
    if (!event_time_ && ImGui::IsItemActive() && ImGui::GetIO().MouseClickedPos[0].x >= left - 7) {
        const auto time = duration * std::clamp((mouse.x - left) / span, 0.f, 1.f);
        if (!drag_duration_)
            Scrub(time);
        else if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            MoveKey(time);
    }

    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, {origin.x + width, origin.y + height}, IM_COL32(24, 32, 44, 255),
                        4);
    const float top = event_time_ ? origin.y + row : tracks_top + row * float(selected_);
    draw->AddRectFilled({origin.x, top}, {origin.x + width, top + row}, IM_COL32(29, 66, 70, 255));
    const int ticks = duration ? std::max(1, int(span / 85)) : 0;
    for (int i = 0; i <= ticks; ++i) {
        const double t = ticks ? duration * (double(i) / ticks) : 0;
        const float x = position(t);
        char text[48];
        std::snprintf(text, sizeof(text), "%.4g", t);
        draw->AddText(
            {std::min(x - 5, origin.x + width - ImGui::CalcTextSize(text).x), origin.y + 6},
            ImGui::GetColorU32(ImGuiCol_TextDisabled), text);
        draw->AddLine({x, origin.y + row - 5}, {x, origin.y + height}, IM_COL32(155, 180, 205, 60));
    }
    if (!clip_->Events.empty()) {
        const float y = origin.y + 1.5f * row;
        draw->AddText({origin.x + 6, y - ImGui::GetFontSize() / 2}, violet, "Events");
        if (hovered_event) {
            ImGui::BeginTooltip();
            ImGui::Text("%.6g s", *hovered_event);
            for (const auto& event : clip_->Events)
                if (event.Time == *hovered_event)
                    ImGui::TextUnformatted(event.Type.c_str());
            ImGui::EndTooltip();
        }
        // One marker per timestamp. The inspector lists simultaneous events in file order.
        double previous = -1;
        for (const auto& event : clip_->Events) {
            if (event.Time == previous)
                continue;
            previous = event.Time;
            const float x = position(event.Time);
            const auto color = event_time_ == event.Time || hovered_event == event.Time ? gold : violet;
            draw->AddLine({x, y - 8}, {x, y + 8}, color, 2);
            draw->AddTriangleFilled({x, y - 8}, {x + 9, y - 4}, {x, y}, color);
        }
    }
    const double playhead = Player().GetTime();
    for (std::size_t i = 0; i < clip_->Tracks.size(); ++i) {
        const float y = tracks_top + row * (float(i) + .5f);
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
                    const bool selected = !event_time_ && i == selected_ && key.Time == playhead;
                    if (near_key)
                        ImGui::SetTooltip("%.6g s", key.Time);
                    draw->AddQuadFilled({x, y - 6}, {x + 6, y}, {x, y + 6}, {x - 6, y},
                                        near_key || selected ? gold : mint);
                }
            },
            clip_->Tracks[i]);
    }
    const float cursor = position(playhead);
    draw->AddLine({cursor, origin.y + row - 6}, {cursor, origin.y + height}, gold, 2);
    draw->AddTriangleFilled({cursor - 5, origin.y + row - 9}, {cursor + 5, origin.y + row - 9},
                            {cursor, origin.y + row - 2}, gold);
}
} // namespace editor
