#include "scene_editor.h"
#include "engine/app/play_session_2d.h"
#include "engine/app/runtime_3d.h"
#include "engine/assets/asset_manager.h"
#include "engine/components/scene_3d.h"
#include "engine/rhi/device.h"
#include "imgui_layer.h"
#include "particle_editor.h"
#include <cmath>

#include "engine/components/animation_player.h"
#include "engine/components/audio_source.h"
#include "engine/components/label.h"
#include "engine/components/localized_text.h"
#include "engine/components/mesh_renderer.h"
#include "engine/components/sprite_animator.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/control.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"
#include "engine/serialization/particle_serializer.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>

namespace editor {
using namespace slop;
namespace {
// Supply editor metadata without installing gameplay, rendering or audio systems.
void RegisterEditorTypes(flecs::world& world) {
    world.component<AnimationPlayer>().add<Inspectable>();
    world.component<SpriteAnimator>().add<Inspectable>();
    world.component<MeshRenderer>().add<Inspectable>();
    world.component<LocalizedText>().add<Inspectable>();
    world.component<ParticleEmitter2D>().add<Inspectable>();
    world.component<Camera2D>().member(&Camera2D::Size, "Size");

    world.component<SpriteRenderer>()
        .member(&SpriteRenderer::PixelsPerUnit, "PixelsPerUnit")
        .member(&SpriteRenderer::Pivot, "Pivot")
        .member(&SpriteRenderer::Color, "Color")
        .member(&SpriteRenderer::Sorting, "Sorting");
    world.component<Label>()
        .member(&Label::Color, "Color")
        .member(&Label::Scale, "Scale")
        .member(&Label::Align, "Align")
        .member(&Label::Wrap, "Wrap");
    world.component<AudioSource>()
        .member(&AudioSource::Volume, "Volume")
        .member(&AudioSource::Pitch, "Pitch")
        .member(&AudioSource::Pan, "Pan")
        .member(&AudioSource::Loop, "Loop")
        .member(&AudioSource::PlayOnAwake, "PlayOnAwake")
        .member(&AudioSource::Bus, "Bus");
}

} // namespace

bool EditField(const std::string& name, SceneValue& value) {
    const auto* label = name.c_str();
    return std::visit(
        [&]<typename T>(T& v) {
            if constexpr (std::is_same_v<T, std::string>)
                return ImGui::InputText(label, &v);
            else if constexpr (std::is_same_v<T, bool>)
                return ImGui::Checkbox(label, &v);
            else if constexpr (std::is_same_v<T, int>)
                return ImGui::DragInt(label, &v);
            else if constexpr (std::is_same_v<T, float>)
                return ImGui::DragFloat(label, &v, .01f);
            else if constexpr (std::is_same_v<T, CollisionFilter3D>) {
                ImGui::PushID(label);
                bool changed = ImGui::InputScalar("Category", ImGuiDataType_U64, &v.Category);
                changed |= ImGui::InputScalar("Mask", ImGuiDataType_U64, &v.Mask);
                ImGui::PopID();
                return changed;
            } else {
                if (name.ends_with("Color") && v.length() >= 3)
                    return v.length() == 3 ? ImGui::ColorEdit3(label, &v.x)
                                           : ImGui::ColorEdit4(label, &v.x);
                return ImGui::DragScalarN(label, ImGuiDataType_Float, &v.x, v.length(), .01f);
            }
        },
        value);
}

SceneEditor::SceneEditor(SceneDefinition scene, GameModule config, std::filesystem::path assets,
                         const ProjectDefinition* startup)
    : game_(config), startup_(startup), assets_(std::move(assets)), name_(scene.Name) {
    world_.import<TransformModule>();
    RegisterSceneComponents(world_);
    RegisterEditorTypes(world_);
    if (config.RegisterComponents)
        config.RegisterComponents(world_);

    // Scene sprites use the scene serializer and scene-relative paths. Only prefabs
    // expose their texture path as an overridable, project-relative field.
    scene_types_ = ReflectSceneComponents(world_);
    if (config.RegisterPrefabs) {
        RegisterPrefabComponents(world_);
        config.RegisterPrefabs(world_);
    } else {
        world_.component<Sprite2D>()
            .member(&Sprite2D::Size, "Size")
            .member(&Sprite2D::Color, "Color");
    }

    project_types_ = ReflectSceneComponents(world_);
    for (auto prefab : Prefabs())
        prefab_names_.emplace_back(prefab.get<PrefabSource>().Name);
    std::ranges::sort(prefab_names_);

    // CoreModule reflects math types for use as fields inside other components.
    const auto core = world_.entity<CoreModule>();
    world_.each([this, core](flecs::entity type, const flecs::Component&, const flecs::Struct&) {
        std::string path = type.path("::", "").c_str();
        if (type.parent() != core && !path.starts_with("flecs::"))
            reflected_types_.emplace(std::move(path), type);
    });
    world_.each(world_.id<Inspectable>(), [this](flecs::entity type) {
        reflected_types_.emplace(type.path("::", "").c_str(), type);
    });
    Append(scene);
    view2d_ = !std::ranges::any_of(entities_, [](flecs::entity e) { return e.has<Camera3D>(); });
}

void SceneEditor::Append(const SceneDefinition& scene) {
    if (!assets_.empty()) {
        for (auto prefab : Prefabs()) {
            const auto* name = prefab.get<PrefabSource>().Name;
            if (std::ranges::any_of(scene.Entities, [&](const SceneNode& node) {
                    return node.Prefab && node.Prefab->Name == name;
                })) {
                if (auto changes = ReadPrefabOverrides(prefab, assets_, project_types_))
                    prefab_overrides_.insert_or_assign(name, std::move(*changes));
                else
                    prefab_overrides_.erase(name);
            }
        }
    }
    auto instance = scene.Instantiate(world_, prefab_overrides_);
    entities_.insert(entities_.end(), instance.Entities.begin(), instance.Entities.end());
    for (auto& [id, nodes] : instance.Prefabs)
        instances_[id].Nodes = std::move(nodes);
}

SceneDefinition SceneEditor::CaptureScene() const {
    SceneDefinition scene{name_, {}};
    for (auto e : entities_) {
        const auto& id = e.get<SceneIdentity>();
        const auto parent = e.parent();
        scene.Entities.push_back(
            {id.Id, id.Name, parent ? parent.get<SceneIdentity>().Id : "", e.get<Transform>()});
        scene.Entities.back().Visible = id.Visible;
        if (auto it = instances_.find(e.id()); it != instances_.end()) {
            if (!it->second.Visual.Error.empty())
                throw std::runtime_error(it->second.Visual.Error);
            scene.Entities.back().Prefab = CapturePrefabOverrides(it->second.Nodes, project_types_);
            continue;
        }
        if (auto* emitter = e.try_get<ParticleEmitter2D>())
            scene.Entities.back().Emitter = *emitter;
        if (auto* sprite = e.try_get<Sprite2D>())
            scene.Entities.back().Sprite = *sprite;
        if (auto* camera = e.try_get<Camera2D>())
            scene.Entities.back().Camera = *camera;
        scene.Entities.back().Components = CaptureSceneComponents(e, scene_types_);
    }
    return scene;
}

void SceneEditor::Save(const std::filesystem::path& path) const {
    SaveScene(path, CaptureScene(), project_types_);
}

static bool VisibleCamera(flecs::entity entity) {
    return entity.has<Camera3D>() && IsSceneVisible(entity);
}

void SceneEditor::RuntimeControls(RenderContext& context) {
    if (runtime_) {
        if (ImGui::Button(runtime_->Paused ? "Resume" : "Pause"))
            runtime_->Paused = !runtime_->Paused;
        ImGui::SameLine();
        if (ImGui::Button("Stop"))
            runtime_.reset();
        return;
    }
    if (!ImGui::Button("Play"))
        return;
    runtime_error_.clear();
    CancelPick();
    auto& runtime = runtime_.emplace(context, view2d_ && game_.OnStart ? startup_ : nullptr);
    if (view2d_)
        Start2D(context);
    else
        runtime.Scene = StartScene3D(runtime.World, CaptureScene(), context.Assets, game_,
                                     Path.parent_path(), prefab_overrides_);
}

glm::ivec2 SceneEditor::UpdateRuntime(ImVec2 size) {
    auto& runtime = *runtime_;
    const auto& io = ImGui::GetIO();
    const auto scale = io.DisplayFramebufferScale;
    const glm::ivec2 pixels{std::max(1, int(size.x * scale.x)), std::max(1, int(size.y * scale.y))};
    if (runtime.Paused || size.x < 1 || size.y < 1) {
        runtime.Input.Release();
        return pixels;
    }
    runtime.Input.Update(ImGui::GetCursorScreenPos(), size);
    runtime.InputFrame = ImGui::GetFrameCount();
    if (auto* session = runtime.World.try_get_mut<PlaySession2D>())
        session->DrawableSize = pixels;
    runtime.Game.RunFrame(std::min(io.DeltaTime, .1f), pixels,
                          runtime.Canvas ? &*runtime.Canvas : nullptr);
    return pixels;
}

void SceneEditor::AssetSaved(const std::filesystem::path& path) {
    for (auto& [id, instance] : instances_)
        instance.Visual.Reload = true;
    for (auto e : entities_) {
        auto* emitter = e.try_get_mut<ParticleEmitter2D>();
        if (!emitter || emitter->AssetPath != path)
            continue;
        ReloadParticleAsset(*emitter);
        playback_ = 0;
        e.modified<ParticleEmitter2D>();
    }
}

void SceneEditor::Tree(flecs::entity e, flecs::entity root) {
    const auto children = GetChildren(e);
    auto flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth |
                 ImGuiTreeNodeFlags_DefaultOpen;
    if (children.empty())
        flags |= ImGuiTreeNodeFlags_Leaf;
    std::size_t index = 0;
    const auto* identity = e.try_get<SceneIdentity>();
    if (identity)
        root = e;
    else {
        auto instance = instances_.find(root.id());
        if (instance == instances_.end())
            return;
        const auto& nodes = instance->second.Nodes;
        auto node = std::ranges::find(nodes, e, &PrefabNode::Entity);
        if (node == nodes.end())
            return;
        index = node - nodes.begin();
    }
    if (selected_ == root && part_ == index)
        flags |= ImGuiTreeNodeFlags_Selected;
    auto label = identity ? identity->Name : std::string(e.name().c_str());
    ImGui::PushID(int(e.id()));
    bool open = ImGui::TreeNodeEx("node", flags, "%s", label.empty() ? "(unnamed)" : label.c_str());
    if (ImGui::IsItemClicked()) {
        CancelPick();
        selected_ = root;
        part_ = index;
    }
    if (open) {
        for (auto child : children)
            Tree(child, root);
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void SceneEditor::Hierarchy() {
    ImGui::BeginDisabled(runtime_.has_value());
    bool add = ImGui::Button("+ Entity");
    ImGui::SameLine();
    ImGui::BeginDisabled(!selected_ || part_ != 0);
    bool child = ImGui::Button("+ Child");
    ImGui::EndDisabled();
    std::string prefab;
    if (!prefab_names_.empty()) {
        ImGui::SameLine();
        if (ImGui::Button("+ Prefab"))
            ImGui::OpenPopup("Add prefab");
        if (ImGui::BeginPopup("Add prefab")) {
            for (const auto& name : prefab_names_)
                if (ImGui::MenuItem(name.c_str()))
                    prefab = name;
            ImGui::EndPopup();
        }
    }
    ImGui::EndDisabled();
    if (add || child || !prefab.empty()) {
        std::string id;
        do {
            id = "entity-" + std::to_string(next_id_++);
        } while (std::ranges::any_of(
            entities_, [&](flecs::entity e) { return e.get<SceneIdentity>().Id == id; }));
        try {
            SceneNode node{id,
                           (prefab.empty() ? "Entity" : prefab) + " " +
                               std::to_string(next_id_ - 1),
                           "",
                           {}};
            if (!prefab.empty()) {
                node.Prefab = PrefabOverrides{prefab, {}};
                node.Local.Position = glm::vec3(center_, 0);
            }
            Append({name_, {std::move(node)}});
            if (child)
                SetParent(entities_.back(), selected_);
            CancelPick();
            selected_ = entities_.back();
            part_ = 0;
            OtherEdit();
            prefab_error_.clear();
        } catch (const std::exception& error) {
            prefab_error_ = error.what();
        }
    }
    if (!prefab_error_.empty())
        ImGui::TextWrapped("%s", prefab_error_.c_str());
    ImGui::Separator();
    if (ImGui::Selectable(name_.empty() ? "(untitled)" : name_.c_str(), !selected_)) {
        CancelPick();
        selected_ = {};
    }
    for (auto e : entities_)
        if (!e.parent())
            Tree(e);
}

void SceneEditor::OtherEdit(bool changed) {
    if (changed) {
        // Undoing a transform must never clear an unrelated unsaved edit.
        clean_depth_.reset();
        Dirty = true;
    }
}

void SceneEditor::TransformChanged(flecs::entity entity, const Transform& before) {
    const auto& current = entity.get<Transform>();
    if (before.Position == current.Position && before.Rotation == current.Rotation &&
        before.Scale == current.Scale)
        return;

    // A continuous drag may change TRS on many frames. Keep only its starting pose.
    if (!editing_transform_ || !Dirty || undo_.back().Entity != entity) {
        if (!Dirty)
            clean_depth_ = undo_.size();
        undo_.push_back({entity, before.Position, before.Rotation, before.Scale});
        editing_transform_ = true;
    }
    entity.modified<Transform>();
    Dirty = true;
}

void SceneEditor::UndoTransform() {
    if (!CanUndoTransform())
        return;
    CancelPick();
    const auto edit = undo_.back();
    undo_.pop_back();
    if (!edit.Entity.is_alive() || !edit.Entity.has<Transform>())
        return;

    auto& t = edit.Entity.get_mut<Transform>();
    t.Position = edit.Position;
    t.Rotation = edit.Rotation;
    t.Scale = edit.Scale;
    edit.Entity.modified<Transform>();
    if (!Dirty)
        clean_depth_.reset();
    Dirty = clean_depth_ != undo_.size();
}

void SceneEditor::Inspector() {
    if (runtime_) {
        ImGui::SeparatorText("Runtime");
        ImGui::TextDisabled("Stop to edit the scene.");
        if (selected_) {
            const auto& identity = selected_.get<SceneIdentity>();
            if (auto entity = runtime_->Scene.Find(identity.Id);
                entity && entity.has<Transform>()) {
                const auto& pose = entity.get<Transform>();
                const auto& p = pose.Position;
                const auto r = glm::degrees(glm::eulerAngles(pose.Rotation));
                ImGui::TextUnformatted(identity.Name.c_str());
                ImGui::Text("Position  %.2f  %.2f  %.2f", p.x, p.y, p.z);
                ImGui::Text("Rotation  %.1f  %.1f  %.1f", r.x, r.y, r.z);
            }
        }
        return;
    }
    if (!selected_) {
        ImGui::SeparatorText("Scene");
        OtherEdit(ImGui::InputText("Name", &name_));
        ImGui::TextDisabled("%zu entities", entities_.size());
        ImGui::SeparatorText("Components");
        ImGui::TextDisabled("%zu registered", reflected_types_.size());
        component_filter_.Draw("Filter", -60.f);
        for (const auto& [path, type] : reflected_types_) {
            if (!component_filter_.PassFilter(path.c_str()))
                continue;
            if (!type.has<flecs::Struct>()) {
                ImGui::BulletText("%s", path.c_str());
                ImGui::SameLine();
                ImGui::TextDisabled("%s", ecs_id_is_tag(world_, type) ? "Tag" : "Runtime");
                continue;
            }
            if (!ImGui::TreeNode(path.c_str()))
                continue;
            for (int i = 0; auto* field = ecs_struct_get_nth_member(world_, type, i); ++i) {
                ImGui::Text("%s", field->name);
                ImGui::SameLine();
                const auto name = world_.entity(field->type).name();
                if (field->count > 1)
                    ImGui::TextDisabled("%s[%d]", name.c_str(), field->count);
                else
                    ImGui::TextDisabled("%s", name.c_str());
            }
            ImGui::TreePop();
        }
        return;
    }
    ImGui::PushID(int(selected_.id()));
    if (part_ == 0) {
        auto& identity = selected_.get_mut<SceneIdentity>();
        OtherEdit(ImGui::InputText("Name", &identity.Name));
        if (view2d_)
            OtherEdit(ImGui::Checkbox("Visible", &identity.Visible));
        const bool managed = view2d_ && selected_.has<Control>() && selected_.has<Rectangle2D>();
        if (managed)
            ImGui::TextDisabled("Control layout sets the 2D bounds.");
        ImGui::BeginDisabled(managed);
        ImGui::SeparatorText(view2d_ ? "Transform2D" : "Local Transform");
        auto& t = selected_.get_mut<Transform>();
        const auto before = t;
        auto angles = glm::degrees(glm::eulerAngles(t.Rotation));
        bool changed;
        if (view2d_) {
            changed = ImGui::DragFloat2("Position", &t.Position.x, .02f);
            float rotation = angles.z;
            if (ImGui::DragFloat("Rotation", &rotation, .5f, 0, 0, "%.1f deg")) {
                t.Rotation = glm::angleAxis(glm::radians(rotation - angles.z), glm::vec3(0, 0, 1)) *
                             t.Rotation;
                changed = true;
            }
            changed |= ImGui::DragFloat2("Scale", &t.Scale.x, .01f);
        } else {
            changed = ImGui::DragFloat3("Position", &t.Position.x, .02f);
            if (ImGui::DragFloat3("Rotation", &angles.x, .5f, 0, 0, "%.1f")) {
                t.Rotation = glm::quat(glm::radians(angles));
                changed = true;
            }
            changed |= ImGui::DragFloat3("Scale", &t.Scale.x, .01f);
        }
        if (changed)
            TransformChanged(selected_, before);
        ImGui::EndDisabled();
    }
    if (auto it = instances_.find(selected_.id()); it != instances_.end()) {
        auto& instance = it->second;
        const auto& source = selected_.target(flecs::IsA).get<PrefabSource>();
        ImGui::SeparatorText("Prefab instance");
        OtherEdit(EditPrefabNode(source, instance.Nodes.at(part_), project_types_, assets_,
                                 instance.Visual.Reload));
        if (!instance.Visual.Error.empty()) {
            ImGui::TextWrapped("%s", instance.Visual.Error.c_str());
            if (ImGui::Button("Retry"))
                instance.Visual.Reload = true;
        }
        ImGui::PopID();
        return;
    }
    auto component = [&]<typename T>(const char* label, auto edit) {
        if (!selected_.has<T>())
            return;
        ImGui::PushID(label);
        ImGui::Separator();
        ImGui::TextUnformatted(label);
        ImGui::SameLine();
        if (ImGui::SmallButton("Remove")) {
            selected_.remove<T>();
            OtherEdit();
        } else if (edit(selected_.get_mut<T>())) {
            selected_.modified<T>();
            OtherEdit();
        }
        ImGui::PopID();
    };
    auto sizeField = [](glm::vec2& size) {
        return ImGui::DragFloat2("Size", &size.x, .02f, .01f, 10000.f, "%.2f",
                                 ImGuiSliderFlags_AlwaysClamp);
    };
    component.operator()<Sprite2D>("Sprite2D", [&](Sprite2D& sprite) {
        bool edited = sizeField(sprite.Size);
        edited |= ImGui::ColorEdit4("Tint", &sprite.Color.x);
        edited |= ImGui::InputText("Texture", &sprite.TexturePath);
        if (ImGui::BeginDragDropTarget()) {
            if (auto* payload = ImGui::AcceptDragDropPayload("TEXTURE_PATH")) {
                std::filesystem::path path = static_cast<const char*>(payload->Data);
                if (!assets_.empty())
                    path = std::filesystem::absolute(path).lexically_normal().lexically_relative(assets_);
                sprite.TexturePath = path.generic_string();
                edited = true;
            }
            ImGui::EndDragDropTarget();
        }
        if (sprite.TexturePath.empty())
            ImGui::TextDisabled("Drop a PNG or JPEG on Texture");
        if (auto it = textures_.find(sprite.TexturePath); it != textures_.end() && !it->second) {
            ImGui::TextUnformatted("Texture unavailable");
            ImGui::SameLine();
            if (ImGui::SmallButton("Retry"))
                textures_.erase(it);
        }
        return edited;
    });
    if (const auto* text = selected_.try_get<Text2D>()) {
        auto it = fonts_.find(text->FontPath);
        if (it != fonts_.end() && !it->second) {
            ImGui::TextUnformatted("Font unavailable");
            if (ImGui::SmallButton("Retry font"))
                fonts_.erase(it);
        }
    }
    component.operator()<Camera2D>("Camera2D",
                                   [&](Camera2D& camera) { return sizeField(camera.Size); });
    component.operator()<ParticleEmitter2D>("ParticleEmitter2D", [&](ParticleEmitter2D& emitter) {
        const bool linked = !emitter.AssetPath.empty();
        const auto label =
            linked ? emitter.AssetPath.filename().string() : "Drop particle .slop here";
        if (ImGui::Button(label.c_str(), {-1, 0}) && linked && emitter.LoadError.empty())
            OpenRequested = emitter.AssetPath;
        if (linked && ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", emitter.AssetPath.string().c_str());
        bool assigned = false;
        if (ImGui::BeginDragDropTarget()) {
            if (auto* payload = ImGui::AcceptDragDropPayload("SLOP_PATH")) {
                try {
                    auto file = std::filesystem::canonical(static_cast<const char*>(payload->Data));
                    emitter = ParticleEmitter2D{LoadParticle2D(file), file};
                    playback_ = 0;
                    assigned = true;
                } catch (const std::exception& error) {
                    linkError_ = error.what();
                    ImGui::OpenPopup("Invalid particle");
                }
            }
            ImGui::EndDragDropTarget();
        }
        if (ImGui::BeginPopup("Invalid particle")) {
            ImGui::TextWrapped("%s", linkError_.c_str());
            ImGui::EndPopup();
        }
        if (assigned)
            return true;
        if (linked) {
            if (ImGui::Button("Reload"))
                AssetSaved(emitter.AssetPath);
            ImGui::SameLine();
            if (ImGui::Button(emitter.LoadError.empty() ? "Make local" : "Reset to local")) {
                if (!emitter.LoadError.empty())
                    emitter = ParticleEmitter2D{};
                emitter.AssetPath.clear();
                return true;
            }
            if (!emitter.LoadError.empty())
                ImGui::TextWrapped("%s", emitter.LoadError.c_str());
            else
                ImGui::TextDisabled("%s  /  %d particles", emitter.Particle.Name.c_str(),
                                    emitter.Particle.Count);
            return false;
        }
        bool edited = ImGui::Checkbox("Loop", &emitter.Particle.Loop);
        edited |= EditParticleSettings(emitter.Particle);
        return edited;
    });
    for (const auto& type : scene_types_) {
        const auto id = type.Id(world_);
        if (!selected_.has(id))
            continue;
        ImGui::PushID(type.Name.c_str());
        ImGui::Separator();
        ImGui::TextUnformatted(type.Name.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Remove")) {
            selected_.remove(id);
            OtherEdit();
        } else {
            auto fields = type.Read(selected_);
            for (const auto& field : type.Fields) {
                auto& value = fields.at(field.Name);
                if (type.Name == "StackLayout" && field.Name == "Direction") {
                    int direction = std::get<std::string>(value) == "HORIZONTAL" ? 0 : 1;
                    if (!ImGui::Combo("Direction", &direction, "Horizontal\0Vertical\0"))
                        continue;
                    value = std::string(direction == 0 ? "HORIZONTAL" : "VERTICAL");
                } else if (type.Name == "RigidBody3D" && field.Name == "Type") {
                    const char* choices[] = {"STATIC", "KINEMATIC", "DYNAMIC"};
                    const auto& current = std::get<std::string>(value);
                    int index = current == "STATIC" ? 0 : current == "KINEMATIC" ? 1 : 2;
                    if (!ImGui::Combo("Type", &index, choices, 3))
                        continue;
                    value = std::string(choices[index]);
                } else if (!EditField(field.Name, value)) {
                    continue;
                }
                type.Write(selected_, {{field.Name, value}});
                OtherEdit();
            }
        }
        ImGui::PopID();
    }
    ImGui::Separator();
    if (ImGui::Button("+ Add Component"))
        ImGui::OpenPopup("Components");
    if (ImGui::BeginPopup("Components")) {
        if (ImGui::MenuItem("Sprite2D", nullptr, false, !selected_.has<Sprite2D>())) {
            selected_.add<Sprite2D>();
            OtherEdit();
        }
        if (ImGui::MenuItem("ParticleEmitter2D", nullptr, false,
                            !selected_.has<ParticleEmitter2D>())) {
            selected_.add<ParticleEmitter2D>();
            playback_ = 0;
            OtherEdit();
        }
        bool hasCamera =
            std::ranges::any_of(entities_, [](flecs::entity e) { return e.has<Camera2D>(); });
        if (ImGui::MenuItem("Camera2D", nullptr, false, !hasCamera)) {
            selected_.add<Camera2D>();
            OtherEdit();
        }
        for (const auto& type : scene_types_) {
            auto id = type.Id(world_);
            if (ImGui::MenuItem(type.Name.c_str(), nullptr, false, !selected_.has(id))) {
                selected_.add(id);
                OtherEdit();
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

void SceneEditor::Preview(RenderContext& context, CommandBuffer& commands) {
    if (!runtime_)
        RunFrame(world_, 0);
    playback_ += ImGui::GetIO().DeltaTime;
    ImGui::BeginDisabled(runtime_.has_value());
    if (ImGui::RadioButton("2D", view2d_)) {
        CancelPick();
        view2d_ = true;
    }
    ImGui::SameLine();
    if (ImGui::RadioButton("3D", !view2d_)) {
        view2d_ = playing_ = false;
        CancelPick();
    }
    ImGui::EndDisabled();
    if (view2d_ || ImGui::GetContentRegionAvail().x >= 17 * ImGui::GetFontSize())
        ImGui::SameLine();
    if (view2d_)
        View2D(context, commands);
    else
        View3D(context, commands);
}

void SceneEditor::View3D(RenderContext& context, CommandBuffer& commands) {
    if (!runtime_ && !std::ranges::any_of(entities_, VisibleCamera)) {
        TransformGuides();
        return;
    }

    try {
        RuntimeControls(context);
        const auto fits = [](float width) {
            const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
            return ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + width <= right;
        };
        if (fits(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x +
                 ImGui::CalcTextSize("Colliders").x))
            ImGui::SameLine();
        ImGui::Checkbox("Colliders", &show_colliders_);
        ImGui::SetItemTooltip("Static: blue  /  Dynamic: green  /  Kinematic: orange  /  Trigger: pink");
        const char* status = !runtime_ ? "Camera preview" : runtime_->Paused ? "Paused" : "Physics";
        if (fits(ImGui::CalcTextSize(status).x)) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", status);
        }
        if (runtime_)
            UpdateRuntime(ImGui::GetContentRegionAvail());
    } catch (const std::exception& error) {
        runtime_.reset();
        runtime_error_ = error.what();
    }
    if (!runtime_error_.empty())
        ImGui::TextWrapped("%s", runtime_error_.c_str());

    const auto size = ImGui::GetContentRegionAvail();
    if (size.x < 1 || size.y < 1)
        return;
    const auto scale = ImGui::GetIO().DisplayFramebufferScale;
    const unsigned w = std::max(1u, unsigned(size.x * scale.x));
    const unsigned h = std::max(1u, unsigned(size.y * scale.y));
    std::vector<flecs::entity> owners;
    RenderScene preview;
    if (!runtime_) {
        try {
            if (auto result = picking_ ? picking_->Poll(world_) : std::nullopt) {
                selected_ = *result;
                part_ = 0;
            }
            preview = PreviewScene(context.Assets, float(w) / h, owners);
        } catch (const std::exception& error) {
            ImGui::TextWrapped("%s", error.what());
            return;
        }
    }
    const auto& scene = runtime_ ? runtime_->World.get<RenderModule>().Rendering.GetScene() : preview;
    if (!scene.View) {
        ImGui::TextDisabled("No visible Camera3D");
        return;
    }
    context.Assets.UploadPending();
    constexpr auto format = TextureFormat::RGBA8_SRGB;
    if (!renderer_3d_) {
        auto viewport = context;
        viewport.OutputFormat = format;
        auto pipeline = std::make_unique<ForwardRenderPipeline>();
        forward_ = pipeline.get();
        renderer_3d_.emplace(viewport, std::move(pipeline));
    }
    if (!target_3d_ || target_3d_->GetWidth() != w || target_3d_->GetHeight() != h)
        target_3d_ = context.Device.CreateTexture(
            {w, h, format, TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});
    renderer_3d_->RenderTo(commands, *target_3d_, scene, *scene.View);
    ImGui::Image(ImGuiLayer::PreviewImage(*target_3d_), size);
    if (show_colliders_)
        DrawColliders();
    if (runtime_)
        return;

    const bool clicked = ImGui::IsItemClicked();
    const auto origin = ImGui::GetItemRectMin();
    const bool using_gizmo = Gizmo3D(*scene.View);
    const bool pick = clicked && !using_gizmo;
    if (!pick && (!selected_ || std::ranges::find(owners, selected_) == owners.end()))
        return;
    if (!picking_)
        picking_.emplace(context);
    picking_->RenderMeshes(context, commands, scene, owners, {w, h});
    if (selected_)
        picking_->Outline(commands, *target_3d_, selected_, std::clamp(int(std::round(2 * scale.x)), 1, 6));
    if (pick) {
        const auto mouse = ImGui::GetMousePos();
        const glm::vec2 uv{(mouse.x - origin.x) / size.x, (mouse.y - origin.y) / size.y};
        const auto pixel = glm::clamp(uv * glm::vec2(w, h), glm::vec2(0), glm::vec2(w - 1, h - 1));
        picking_->CopyPixel(context.Device, commands, glm::uvec2(pixel));
    }
}

// Editing has no runtime systems. Preview the authored values without advancing the world.
RenderScene SceneEditor::PreviewScene(AssetManager& assets, float aspect,
                                      std::vector<flecs::entity>& owners) const {
    RenderScene scene;
    for (auto entity : entities_) {
        if (!IsSceneVisible(entity))
            continue;
        const auto& pose = entity.get<Transform>();
        if (!scene.View && entity.has<Camera3D>()) {
            scene.View = entity.get<Camera3D>().MakeCamera(aspect);
            scene.View->SetPosition(glm::vec3(pose.WorldMatrix[3]));
            scene.View->SetRotation(pose.WorldRotation);
        }
        if (auto* sun = entity.try_get<DirectionalLight>())
            scene.Sun = *sun;
        if (auto* point = entity.try_get<PointLight>())
            scene.PointLights.push_back(*point);
        if (auto* spot = entity.try_get<SpotLight>())
            scene.SpotLights.push_back(*spot);
    }
    // Prefab children can carry their own model without a scene-local ID.
    std::string model_error;
    world_.each([&](flecs::entity entity, const Model3D& model, const Transform& transform) {
        const auto& matrix = transform.WorldMatrix;
        if (!model_error.empty() || model.Path.empty() || !IsSceneVisible(entity) ||
            glm::determinant(glm::mat3(matrix)) == 0)
            return;
        try {
            const auto path = std::filesystem::absolute(Path.parent_path() / model.Path);
            scene.MeshItems.push_back({assets.LoadModel(path), matrix});
            auto owner = entity;
            while (owner && !owner.has<SceneIdentity>())
                owner = owner.parent();
            owners.push_back(owner);
        } catch (const std::exception& error) {
            model_error = error.what();
        }
    });
    if (!model_error.empty())
        throw std::runtime_error(model_error);
    return scene;
}

void SceneEditor::TransformGuides() {
    ImGui::TextDisabled("Isometric  /  Transform guides");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(120);
    ImGui::SliderFloat("Zoom", &zoom_, 10, 150, "%.0f");
    if (std::ranges::any_of(entities_,
                            [](flecs::entity e) { return e.has<ParticleEmitter2D>(); })) {
        ImGui::SameLine();
        if (ImGui::Button("Restart FX"))
            playback_ = 0;
    }
    const auto start = ImGui::GetCursorScreenPos(), size = ImGui::GetContentRegionAvail();
    if (size.x <= 0 || size.y <= 0)
        return;
    auto* draw = ImGui::GetWindowDrawList();
    const ImVec2 end{start.x + size.x, start.y + size.y};
    draw->PushClipRect(start, end, true);
    draw->AddRectFilled(start, end, IM_COL32(3, 5, 9, 255));
    auto project = [&](glm::vec3 p) {
        return ImVec2{start.x + size.x * .5f + (p.x - p.z) * .7071f * zoom_,
                      start.y + size.y * .5f + ((p.x + p.z) * .4082f - p.y * .8165f) * zoom_};
    };
    for (int i = -20; i <= 20; ++i) {
        auto color = i == 0 ? IM_COL32(44, 85, 100, 190) : IM_COL32(27, 38, 54, 52);
        draw->AddLine(project({i, 0, -20}), project({i, 0, 20}), color);
        draw->AddLine(project({-20, 0, i}), project({20, 0, i}), color);
    }
    int remaining = 100000;
    bool limited = false;
    for (auto e : entities_) {
        const auto& matrix = e.get<Transform>().WorldMatrix;
        auto corner = [&](int n) {
            return project(matrix * glm::vec4{(n & 1) ? .5f : -.5f, (n & 2) ? .5f : -.5f,
                                              (n & 4) ? .5f : -.5f, 1});
        };
        const auto color =
            e == selected_ ? IM_COL32(76, 238, 177, 255) : IM_COL32(166, 184, 210, 255);
        for (int i = 0; i < 8; ++i)
            for (int bit : {1, 2, 4})
                if (!(i & bit))
                    draw->AddLine(corner(i), corner(i | bit), color, 1.6f);
        const auto center = project(matrix[3]);
        if (auto* emitter = e.try_get<ParticleEmitter2D>()) {
            const auto& p = emitter->Particle;
            if (p.Loop || playback_ < p.Duration) {
                const float age = float(std::fmod(playback_, p.Duration) / p.Duration);
                const int count = std::min(remaining, p.Count);
                limited |= count < p.Count;
                remaining -= count;
                for (int i = 0; i < count; ++i) {
                    auto frame = ParticleSystem2D::Sample(p, {center.x, center.y}, i, age);
                    const auto& c = frame.Color;
                    const auto pos = frame.Position;
                    draw->AddRectFilled({pos.x, pos.y},
                                        {pos.x + frame.Size.x, pos.y + frame.Size.y},
                                        ImGui::GetColorU32({c.r, c.g, c.b, c.a}));
                }
            }
        }
        const auto& name = e.get<SceneIdentity>().Name;
        const ImVec2 label{center.x + zoom_ * .71f + 8, center.y - ImGui::GetFontSize() * .5f};
        draw->AddText(label, color, name.c_str());
    }
    if (limited)
        draw->AddText({start.x + 14, start.y + 14}, IM_COL32_WHITE,
                      "Preview limited to 100,000 particles");
    if (entities_.empty())
        draw->AddText({start.x + 14, start.y + 14}, IM_COL32_WHITE,
                      "Use + Entity in Hierarchy to start.");
    draw->PopClipRect();
    ImGui::Dummy(size);
}
} // namespace editor
