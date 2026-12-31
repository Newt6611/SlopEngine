#pragma once

#include "document.h"
#include "editor.h"
#include "engine/app/game_runtime.h"
#include "engine/assets/asset_manager.h"
#include "engine/assets/font.h"
#include "engine/assets/sprite.h"
#include "engine/components/transform.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/forward_render_pipeline.h"
#include "engine/renderer/renderer.h"
#include "engine/renderer/sprite_pass.h"
#include "engine/serialization/slop_file.h"
#include "picking_pass.h"
#include "prefab_editor.h"
#include "viewport_input.h"
#include <flecs.h>
#include <imgui.h>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace editor {
bool EditField(const std::string& name, slop::SceneValue& value);

class SceneEditor final : public Document {
public:
    explicit SceneEditor(slop::SceneDefinition scene, slop::GameModule config = {},
                         std::filesystem::path assets = {},
                         const slop::ProjectDefinition* startup = nullptr);
    const slop::SceneRegistry& ProjectTypes() const { return project_types_; }
    auto Prefabs() const { return slop::RegisteredPrefabs(world_); }
    void Save(const std::filesystem::path& path) const override;
    void AssetSaved(const std::filesystem::path& path) override;
    [[nodiscard]] bool CanUndoTransform() const {
        return !runtime_ && !playing_ && !editing_transform_ && !undo_.empty();
    }
    void UndoTransform();
    void Deactivate() override {
        if (runtime_)
            runtime_->Input.Release();
    }
    void AfterSubmit() override {
        if (runtime_ && runtime_->InputFrame != ImGui::GetFrameCount())
            runtime_->Input.Release();
        if (!ImGui::IsMouseDown(0) && !ImGui::IsAnyItemActive())
            editing_transform_ = false;
        if (picking_)
            picking_->AfterSubmit();
    }
    void Hierarchy() override;
    void Inspector() override;
    void Preview(slop::RenderContext&, slop::CommandBuffer&) override;

private:
    struct TransformEdit {
        flecs::entity Entity;
        glm::vec3 Position;
        glm::quat Rotation;
        glm::vec3 Scale;
    };
    std::vector<TransformEdit> undo_;
    std::optional<std::size_t> clean_depth_;
    bool editing_transform_ = false;
    void TransformChanged(flecs::entity entity, const slop::Transform& before);
    void OtherEdit(bool changed = true);
    struct Runtime {
        Runtime(slop::RenderContext& context, const slop::ProjectDefinition* project)
            : Assets(project ? std::make_unique<slop::AssetManager>(context.Device, *project, false)
                             : nullptr),
              Game(Input, Assets ? *Assets : context.Assets) {}
        std::unique_ptr<slop::AssetManager> Assets;
        ViewportInput Input;
        int InputFrame = -1;
        std::optional<slop::Canvas2D> Canvas;
        // Game systems may borrow the renderer's pipeline until their world is destroyed.
        std::optional<slop::Renderer> Renderer;
        slop::GameRuntime Game;
        flecs::world& World = Game.GetWorld();
        flecs::entity Camera;
        std::unique_ptr<slop::Texture> Target;
        slop::SceneInstance Scene;
        bool Paused = false;
    };
    std::optional<Runtime> runtime_;
    std::string runtime_error_;
    slop::GameModule game_;
    const slop::ProjectDefinition* startup_;
    std::map<std::string, slop::PrefabOverrides> prefab_overrides_;
    [[nodiscard]] slop::SceneDefinition CaptureScene() const;
    void RuntimeControls(slop::RenderContext& context);
    glm::ivec2 UpdateRuntime(ImVec2 size);
    void Start2D(slop::RenderContext& context);
    void Play2D(slop::RenderContext& context, slop::CommandBuffer& commands);
    slop::RenderScene PreviewScene(slop::AssetManager& assets, float aspect,
                                   std::vector<flecs::entity>& owners) const;

    flecs::world world_;
    slop::SceneRegistry scene_types_, project_types_;
    struct Instance {
        slop::PrefabNodes Nodes;
        PrefabVisual Visual;
    };
    std::filesystem::path assets_;
    std::vector<std::string> prefab_names_;
    std::map<flecs::entity_t, Instance> instances_;
    std::size_t part_ = 0;
    void Append(const slop::SceneDefinition& scene);
    std::map<std::string, flecs::entity> reflected_types_;
    ImGuiTextFilter component_filter_;
    std::vector<flecs::entity> entities_;
    flecs::entity selected_;
    std::string name_, linkError_, prefab_error_;
    int next_id_ = 1;
    double playback_ = 0;
    float zoom_ = 54;
    bool view2d_ = true, playing_ = false;
    enum class GizmoTool { TRANSLATE, ROTATE, SCALE };
    GizmoTool tool_ = GizmoTool::TRANSLATE;
    float pixels_ = 40;
    glm::vec2 center_{};
    flecs::entity dragging_, pick_guide_;
    flecs::entity_t pressed_button_ = 0;
    glm::vec2 grab_{}, pick_origin_{};
    void CancelPick() {
        if (picking_)
            picking_->Cancel();
        dragging_ = {};
    }
    slop::SpritePass sprites_;
    std::optional<PickingPass> picking_;
    std::unique_ptr<slop::Texture> target_;
    std::unordered_map<std::string, const slop::Sprite*> textures_;
    std::unordered_map<std::string, slop::Font*> fonts_;
    void GizmoShortcuts();
    bool Gizmo3D(const slop::Camera& camera);
    void View2D(slop::RenderContext&, slop::CommandBuffer&);
    std::optional<slop::Renderer> renderer_3d_;
    const slop::ForwardRenderPipeline* forward_ = nullptr; // Owned by renderer_3d_.
    std::unique_ptr<slop::Texture> target_3d_;
    void View3D(slop::RenderContext&, slop::CommandBuffer&);
    bool show_colliders_ = false;
    void DrawColliders();
    void TransformGuides();
    void Tree(flecs::entity entity, flecs::entity root = {});
};
} // namespace editor
