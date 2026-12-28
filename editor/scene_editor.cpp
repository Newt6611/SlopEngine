#include "scene_editor.h"
#include "particle_editor.h"
#include <cmath>

#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"
#include "engine/serialization/particle_serializer.h"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>

#include <algorithm>
#include <unordered_map>

namespace editor {
using namespace slop;
namespace {
struct Identity {
    std::string Id, Name;
};
bool EditField(const std::string& name, SceneValue& value) {
    const auto* label = name.c_str();
    return std::visit(
        [&]<typename T>(T& v) {
            if constexpr (std::is_same_v<T, bool>)
                return ImGui::Checkbox(label, &v);
            else if constexpr (std::is_same_v<T, float>)
                return ImGui::DragFloat(label, &v, .01f);
            else {
                if (name == "Color" && v.length() >= 3)
                    return v.length() == 3 ? ImGui::ColorEdit3(label, &v.x)
                                           : ImGui::ColorEdit4(label, &v.x);
                return ImGui::DragScalarN(label, ImGuiDataType_Float, &v.x, v.length(), .01f);
            }
        },
        value);
}
} // namespace

SceneEditor::SceneEditor(const SceneDefinition& scene) : name_(scene.Name) {
    world_.import<TransformModule>();
    RegisterSceneComponents(world_);
    std::unordered_map<std::string, flecs::entity> ids;
    for (const auto& node : scene.Entities) {
        auto e = world_.entity();
        e.set<Identity>({node.Id, node.Name}).set<Transform>(node.Local);
        if (node.Emitter)
            e.set<ParticleEmitter2D>(*node.Emitter);
        if (node.Sprite)
            e.set<Sprite2D>(*node.Sprite);
        if (node.Camera)
            e.set<Camera2D>(*node.Camera);
        ApplySceneComponents(e, node.Components);
        ids.emplace(node.Id, e);
        entities_.push_back(e);
    }
    for (const auto& node : scene.Entities)
        if (!node.Parent.empty())
            SetParent(ids.at(node.Id), ids.at(node.Parent));
}

void SceneEditor::Save(const std::filesystem::path& path) const {
    SceneDefinition scene{name_, {}};
    for (auto e : entities_) {
        const auto& id = e.get<Identity>();
        const auto parent = e.parent();
        scene.Entities.push_back(
            {id.Id, id.Name, parent ? parent.get<Identity>().Id : "", e.get<Transform>()});
        if (auto* emitter = e.try_get<ParticleEmitter2D>())
            scene.Entities.back().Emitter = *emitter;
        if (auto* sprite = e.try_get<Sprite2D>())
            scene.Entities.back().Sprite = *sprite;
        if (auto* camera = e.try_get<Camera2D>())
            scene.Entities.back().Camera = *camera;
        scene.Entities.back().Components = CaptureSceneComponents(e);
    }
    SaveScene(path, scene);
}

void SceneEditor::AssetSaved(const std::filesystem::path& path) {
    for (auto e : entities_) {
        auto* emitter = e.try_get_mut<ParticleEmitter2D>();
        if (!emitter || emitter->AssetPath != path)
            continue;
        ReloadParticleAsset(*emitter);
        playback_ = 0;
        e.modified<ParticleEmitter2D>();
    }
}

void SceneEditor::Tree(flecs::entity e) {
    const auto children = GetChildren(e);
    auto flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth |
                 ImGuiTreeNodeFlags_DefaultOpen;
    if (children.empty())
        flags |= ImGuiTreeNodeFlags_Leaf;
    if (selected_ == e)
        flags |= ImGuiTreeNodeFlags_Selected;
    const auto& id = e.get<Identity>();
    bool open = ImGui::TreeNodeEx(id.Id.c_str(), flags, "%s",
                                  id.Name.empty() ? "(unnamed)" : id.Name.c_str());
    if (ImGui::IsItemClicked())
        selected_ = e;
    if (open) {
        for (auto child : children)
            Tree(child);
        ImGui::TreePop();
    }
}

void SceneEditor::Hierarchy() {
    bool add = ImGui::Button("+ Entity");
    ImGui::SameLine();
    ImGui::BeginDisabled(!selected_);
    bool child = ImGui::Button("+ Child");
    ImGui::EndDisabled();
    if (add || child) {
        std::string id;
        do {
            id = "entity-" + std::to_string(next_id_++);
        } while (std::ranges::any_of(entities_,
                                     [&](flecs::entity e) { return e.get<Identity>().Id == id; }));
        auto e = child ? AddChild(selected_) : world_.entity();
        e.set<Identity>({id, "Entity " + std::to_string(next_id_ - 1)}).add<Transform>();
        entities_.push_back(e);
        selected_ = e;
        Dirty = true;
    }
    ImGui::Separator();
    if (ImGui::Selectable(name_.empty() ? "(untitled)" : name_.c_str(), !selected_))
        selected_ = {};
    for (auto e : entities_)
        if (!e.parent())
            Tree(e);
}

void SceneEditor::Inspector() {
    if (!selected_) {
        ImGui::SeparatorText("Scene");
        Dirty |= ImGui::InputText("Name", &name_);
        ImGui::TextDisabled("%zu entities", entities_.size());
        return;
    }
    ImGui::PushID(int(selected_.id()));
    auto& identity = selected_.get_mut<Identity>();
    Dirty |= ImGui::InputText("Name", &identity.Name);
    ImGui::SeparatorText(view2d_ ? "Transform2D" : "Local Transform");
    auto& t = selected_.get_mut<Transform>();
    auto angles = glm::degrees(glm::eulerAngles(t.Rotation));
    bool changed;
    if (view2d_) {
        changed = ImGui::DragFloat2("Position", &t.Position.x, .02f);
        float rotation = angles.z;
        if (ImGui::DragFloat("Rotation", &rotation, .5f, 0, 0, "%.1f deg")) {
            t.Rotation =
                glm::angleAxis(glm::radians(rotation - angles.z), glm::vec3(0, 0, 1)) * t.Rotation;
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
    if (changed) {
        selected_.modified<Transform>();
        Dirty = true;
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
            Dirty = true;
        } else if (edit(selected_.get_mut<T>())) {
            selected_.modified<T>();
            Dirty = true;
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
                sprite.TexturePath = static_cast<const char*>(payload->Data);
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
    for (const auto& type : ComponentRegistry()) {
        const auto id = type.Id(world_);
        if (!selected_.has(id))
            continue;
        ImGui::PushID(type.Name.c_str());
        ImGui::Separator();
        ImGui::TextUnformatted(type.Name.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton("Remove")) {
            selected_.remove(id);
            Dirty = true;
        } else {
            auto fields = type.Read(selected_);
            for (const auto& field : type.Fields) {
                auto& value = fields.at(field.Name);
                if (EditField(field.Name, value)) {
                    type.Write(selected_, {{field.Name, value}});
                    Dirty = true;
                }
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
            Dirty = true;
        }
        if (ImGui::MenuItem("ParticleEmitter2D", nullptr, false,
                            !selected_.has<ParticleEmitter2D>())) {
            selected_.add<ParticleEmitter2D>();
            playback_ = 0;
            Dirty = true;
        }
        bool hasCamera =
            std::ranges::any_of(entities_, [](flecs::entity e) { return e.has<Camera2D>(); });
        if (ImGui::MenuItem("Camera2D", nullptr, false, !hasCamera)) {
            selected_.add<Camera2D>();
            Dirty = true;
        }
        for (const auto& type : ComponentRegistry()) {
            auto id = type.Id(world_);
            if (ImGui::MenuItem(type.Name.c_str(), nullptr, false, !selected_.has(id))) {
                selected_.add(id);
                Dirty = true;
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopID();
}

void SceneEditor::Preview(RenderContext& context, CommandBuffer& commands) {
    RunFrame(world_, 0);
    playback_ += ImGui::GetIO().DeltaTime;
    if (ImGui::RadioButton("2D", view2d_))
        view2d_ = true;
    ImGui::SameLine();
    if (ImGui::RadioButton("3D", !view2d_)) {
        view2d_ = playing_ = false;
        dragging_ = {};
    }
    ImGui::SameLine();
    if (view2d_)
        View2D(context, commands);
    else
        View3D();
}

void SceneEditor::View3D() {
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
        const auto& name = e.get<Identity>().Name;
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
