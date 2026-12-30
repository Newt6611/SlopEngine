#pragma once

#include "document.h"
#include "engine/app/project.h"
#include "engine/assets/audio_cue.h"
#include "engine/audio/audio_system.h"

#include <optional>

namespace editor {
class AudioCuePreview final : public Document {
public:
    AudioCuePreview(slop::AudioCue cue, const slop::ProjectDefinition& project,
                    std::optional<slop::AudioSystem>& audio);
    void Inspector() override;
    void Preview(slop::RenderContext&, slop::CommandBuffer&) override;
    void Save(const std::filesystem::path&) const override;
    bool CanSave() const override { return false; }

private:
    slop::AudioCue cue_;
    const slop::ProjectDefinition& project_;
    std::optional<slop::AudioSystem>& audio_;
    bool failed_ = false;
};
} // namespace editor
