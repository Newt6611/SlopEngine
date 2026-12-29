#pragma once

#include "document.h"
#include "engine/assets/animation_clip.h"
#include "engine/components/animation_player.h"

#include <optional>

namespace editor {
class AnimationEditor final : public Document {
public:
    explicit AnimationEditor(const slop::AnimationClip& clip);
    void Save(const std::filesystem::path& path) const override;

private:
    void Hierarchy() override;
    void Inspector() override;
    void Preview(slop::RenderContext&, slop::CommandBuffer&) override;
    void Timeline();
    void Scrub(double time);

    void ReplaceTrack(slop::AnimationClip::Track track, double time);
    void MoveKey(double time);

    std::optional<slop::AnimationClip> clip_;
    slop::AnimationLibrary library_;
    slop::AnimationPlayer player_{library_};
    std::size_t selected_ = 0;
    std::optional<double> drag_duration_;
    bool loop_ = true;
};
} // namespace editor
