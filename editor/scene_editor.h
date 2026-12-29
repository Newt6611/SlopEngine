#pragma once

#include "document.h"
#include "editor.h"
#include "engine/assets/sprite.h"
#include "engine/renderer/sprite_pass.h"
#include "engine/serialization/slop_file.h"
#include <flecs.h>
#include <imgui.h>
#include <map>
#include <unordered_map>

namespace editor {
bool EditField(const std::string& name, slop::SceneValue& value);

class SceneEditor final : public Document {
public:
    explicit SceneEditor(const slop::SceneDefinition& scene, slop::EditorConfig config = {});
    slop::SceneRegistry ProjectTypes() { return slop::ReflectSceneComponents(world_); }
    auto Prefabs() const { return slop::RegisteredPrefabs(world_); }
    void Save(const std::filesystem::path& path) const override;
    void AssetSaved(const std::filesystem::path& path) override;
    void Hierarchy() override;
    void Inspector() override;
    void Preview(slop::RenderContext&, slop::CommandBuffer&) override;

private:
    flecs::world world_;
    slop::SceneRegistry scene_types_;
    std::map<std::string, flecs::entity> reflected_types_;
    ImGuiTextFilter component_filter_;
    std::vector<flecs::entity> entities_;
    flecs::entity selected_;
    std::string name_, linkError_;
    int next_id_ = 1;
    double playback_ = 0;
    float zoom_ = 54;
    bool view2d_ = true, playing_ = false;
    float pixels_ = 40;
    glm::vec2 center_{};
    flecs::entity dragging_;
    glm::vec2 grab_{};
    slop::SpritePass sprites_;
    std::unique_ptr<slop::Texture> target_;
    std::unordered_map<std::string, const slop::Sprite*> textures_;
    void View2D(slop::RenderContext&, slop::CommandBuffer&);
    void View3D();
    void Tree(flecs::entity entity);
};
} // namespace editor
