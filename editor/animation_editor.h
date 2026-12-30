#pragma once

#include "document.h"
#include "engine/app/game_module.h"
#include "engine/assets/animation_clip.h"
#include "engine/components/animation_player.h"
#include "engine/renderer/sprite_pass.h"

#include <map>
#include <optional>

namespace slop {
struct Sprite;
}

namespace editor {
class AnimationEditor final : public Document {
public:
    explicit AnimationEditor(const slop::AnimationClip& clip, slop::GameModule config = {});
    void LoadPreviewImage(slop::AssetManager& assets, const std::filesystem::path& path,
                          bool restoring = false);
    void Save(const std::filesystem::path& path) const override;

private:
    void Hierarchy() override;
    void Inspector() override;
    void Preview(slop::RenderContext&, slop::CommandBuffer&) override;
    void Timeline();
    void BuildPreview();
    void ApplyPreviewImage();
    void UpdatePreview(float delta);
    void DrawPreview(slop::RenderContext&, slop::CommandBuffer&);
    slop::AnimationPlayer& Player() { return root_.get_mut<slop::AnimationPlayer>(); }
    void Scrub(double time);
    void SelectEvents(double time);
    std::size_t FirstTrackRow() const { return clip_->Events.empty() ? 1 : 2; }

    void TrackControls();
    void SetTracks(std::vector<slop::AnimationClip::Track> tracks, double time);
    void ReplaceTrack(slop::AnimationClip::Track track, double time);
    void MoveKey(double time);

    std::optional<slop::AnimationClip> clip_;
    slop::AnimationLibrary library_;
    flecs::world world_;
    flecs::entity root_;
    std::map<std::string, flecs::entity> targets_;
    std::string target_path_;
    std::string preview_error_;
    flecs::entity image_target_;
    std::vector<flecs::entity> placeholder_eyes_;
    const slop::Sprite* preview_image_ = nullptr;
    std::filesystem::path image_path_;
    std::string image_error_;
    slop::SpritePass sprites_;
    std::unique_ptr<slop::Texture> target_;
    glm::vec2 center_{};
    float view_height_ = 6.f;

    std::size_t selected_ = 0;
    std::optional<double> event_time_;
    std::optional<double> drag_duration_;
    bool loop_ = true;
};
} // namespace editor
