#include "audio_cue_preview.h"

#include <imgui.h>
#include <stdexcept>
#include <utility>

namespace editor {
namespace {
const char* BusName(slop::AudioBus bus) {
    using enum slop::AudioBus;
    switch (bus) {
    case MASTER:
        return "Master";
    case MUSIC:
        return "Music";
    case SFX:
        return "SFX";
    case UI:
        return "UI";
    }
    return "Unknown";
}
} // namespace

AudioCuePreview::AudioCuePreview(slop::AudioCue cue, const slop::ProjectDefinition& project,
                                 std::optional<slop::AudioSystem>& audio)
    : cue_(std::move(cue)), project_(project), audio_(audio) {}

void AudioCuePreview::Save(const std::filesystem::path&) const {
    throw std::runtime_error("Audio cues are read-only.");
}

void AudioCuePreview::Inspector() {
    ImGui::SeparatorText("Audio Cue");
    ImGui::TextDisabled("Read-only");
    ImGui::TextWrapped("Clip: %s", cue_.Clip.c_str());
    ImGui::Text("Bus: %s", BusName(cue_.Bus));
    ImGui::Text("Volume: %.3g", cue_.Volume);
    if (cue_.MinPitch == cue_.MaxPitch)
        ImGui::Text("Pitch: %.4g", cue_.MinPitch);
    else
        ImGui::Text("Pitch: %.4g to %.4g", cue_.MinPitch, cue_.MaxPitch);
    ImGui::Text("Priority: %d", cue_.Priority);
    ImGui::Text("Music duck: %.3g s", cue_.DuckSeconds);
    ImGui::Text("Restart oldest: %s", cue_.RestartOldest ? "Yes" : "No");
}

void AudioCuePreview::Preview(slop::RenderContext&, slop::CommandBuffer&) {
    ImGui::SeparatorText("Audio preview");
    ImGui::TextWrapped("%s", cue_.Clip.c_str());
    if (project_.Assets.empty()) {
        ImGui::TextWrapped("Open the project .slop file to resolve this clip.");
        return;
    }
    if (!project_.Sounds.contains(cue_.Clip)) {
        ImGui::TextWrapped("Clip not found in %s.", project_.Name.c_str());
        return;
    }
    if (!audio_)
        audio_.emplace().Preload(project_);
    if (!audio_->IsAvailable() || !audio_->GetClip(cue_.Clip)) {
        ImGui::TextWrapped(audio_->IsAvailable() ? "Cannot decode the clip."
                                                 : "Audio unavailable.");
        return;
    }
    ImGui::Spacing();
    if (ImGui::Button("Play", {90, 32})) {
        audio_->StopOneShots();
        failed_ = !audio_->PlayOneShot(cue_);
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!audio_->IsPlaying());
    if (ImGui::Button("Stop", {90, 32}))
        audio_->StopOneShots();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::TextDisabled("%s", failed_               ? "Playback failed"
                              : audio_->IsPlaying() ? "Playing"
                                                    : "Ready");
}
} // namespace editor
