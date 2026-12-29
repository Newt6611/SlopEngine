#pragma once

#include "document.h"
#include "editor.h"
#include "engine/assets/animation_clip.h"
#include "engine/assets/particle_definition_2d.h"
#include "engine/assets/sprite.h"
#include "engine/renderer/sprite_pass.h"
#include "engine/serialization/prefab.h"

namespace slop {
class Canvas2D;
class Font;
struct Text2D;
}

namespace editor {
// Keep the font atlas independent of viewport zoom.
inline constexpr int preview_font_height = 64;
void DrawPreviewText(slop::Canvas2D& canvas, const slop::Text2D& text, slop::Font& font,
                     const glm::mat4& model, glm::vec4 color);

bool EditPrefabNode(const slop::PrefabSource& source, const slop::PrefabNode& node,
                    const slop::SceneRegistry& types, const std::filesystem::path& assets,
                    bool& reload);

class PrefabVisual {
public:
    bool Reload = true;
    std::string Error;
    float Duration = 0;
    bool HasLoop = false;
    void Load(slop::RenderContext& context, const slop::PrefabNodes& nodes,
              const std::filesystem::path& assets);
    static bool Hit(const slop::PrefabNodes& nodes, glm::vec2 point);
    void Draw(slop::Canvas2D& canvas, const slop::PrefabNodes& nodes, glm::vec2 origin,
              float time) const;
    bool Empty() const { return layers_.empty(); }

private:
    struct Layer {
        slop::Font* Typeface = nullptr;
        const slop::Sprite* Image = nullptr;
        std::optional<slop::AnimationClip> Clip;
        std::optional<slop::ParticleDefinition2D> Particles;
        float PixelsPerUnit = 1;
        bool Loop = false;
    };
    std::map<flecs::entity_t, Layer> layers_;
};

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
    void AssetSaved(const std::filesystem::path&) override { visual_.Reload = true; }

    std::filesystem::path assets_;
    PrefabVisual visual_;
    slop::SpritePass sprites_;
    std::unique_ptr<slop::Texture> target_;
    float time_ = 0;
    bool playing_ = false;
    flecs::world world_;
    flecs::entity prefab_;
    slop::SceneRegistry types_;
    slop::PrefabNodes nodes_;
    std::size_t selected_ = 0;
};
} // namespace editor
