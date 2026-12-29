#pragma once

#include "document.h"
#include "editor.h"
#include "engine/assets/animation_clip.h"
#include "engine/assets/particle_definition_2d.h"
#include "engine/assets/sprite.h"
#include "engine/renderer/sprite_pass.h"
#include "engine/serialization/prefab.h"

namespace editor {
class PrefabEditor final : public Document {
public:
    PrefabEditor(const slop::PrefabOverrides& changes, slop::EditorConfig config,
                 std::filesystem::path assets = {});
    void Save(const std::filesystem::path& path) const override;
    void Hierarchy() override;
    void Inspector() override;
    void Preview(slop::RenderContext&, slop::CommandBuffer&) override;

private:
    void DrawSprite(slop::RenderContext& context, slop::CommandBuffer& commands);
    void AssetSaved(const std::filesystem::path&) override { reload_ = true; }

    std::filesystem::path assets_;
    struct Layer {
        const slop::Sprite* Image = nullptr;
        std::optional<slop::AnimationClip> Clip;
        std::optional<slop::ParticleDefinition2D> Particles;
        float PixelsPerUnit = 1;
    };
    std::map<flecs::entity_t, Layer> layers_;
    slop::SpritePass sprites_;
    std::unique_ptr<slop::Texture> target_;
    float duration_ = 0;
    std::string error_;
    float time_ = 0;
    bool reload_ = true, playing_ = false;
    flecs::world world_;
    flecs::entity prefab_;
    slop::SceneRegistry types_;
    slop::PrefabNodes nodes_;
    std::size_t selected_ = 0;
};
} // namespace editor
