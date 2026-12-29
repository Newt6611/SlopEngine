#include "prefab_editor.h"
#include "engine/assets/asset_manager.h"
#include "engine/components/button_style.h"
#include "engine/components/scene_2d.h"
#include "engine/modules/modules.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/particle_system_2d.h"
#include "engine/rhi/device.h"
#include "engine/systems/ui_render_system.h"
#include "engine/serialization/animation_serializer.h"
#include "engine/serialization/particle_serializer.h"
#include "imgui_layer.h"
#include "scene_editor.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>
#include <stdexcept>

namespace editor {
using namespace slop;

void DrawPreviewText(Canvas2D& canvas, const Text2D& text, Font& font, const glm::mat4& model,
                     glm::vec4 color) {
    const float scale = text.Size / preview_font_height;
    auto position = text.Offset * glm::vec2(1, -1);
    if (text.Centered)
        position -= font.MeasureText(text.Text, scale, text.WrapWidth) * .5f;
    const auto first = canvas.GetScene().SpriteItems.size();
    canvas.DrawText(font, text.Text, position, color, scale, TextAlign::LEFT, text.WrapWidth);
    canvas.TransformSprites(first, model);
}

PrefabEditor::PrefabEditor(const PrefabOverrides& changes, EditorConfig config,
                           std::filesystem::path assets)
    : assets_(std::move(assets)) {
    if (!config.RegisterPrefabs)
        throw std::runtime_error("Open the project before opening its prefabs.");
    world_.import<TransformModule>();
    RegisterSceneComponents(world_);
    config.RegisterComponents(world_);
    RegisterPrefabComponents(world_);
    config.RegisterPrefabs(world_);
    types_ = ReflectSceneComponents(world_);
    for (auto entity : RegisteredPrefabs(world_)) {
        if (changes.Name == entity.get<PrefabSource>().Name) {
            prefab_ = entity;
            break;
        }
    }
    if (!prefab_)
        throw std::runtime_error("Unknown prefab: " + changes.Name);
    nodes_ = CapturePrefabNodes(prefab_, types_);
    ApplyPrefabOverrides(prefab_, changes, types_);
}

void PrefabEditor::Save(const std::filesystem::path& path) const {
    if (!visual_.Error.empty())
        throw std::runtime_error(visual_.Error);
    auto changes = CapturePrefabOverrides(nodes_, types_);
    if (!path.parent_path().empty())
        std::filesystem::create_directories(path.parent_path());
    SavePrefabOverrides(path, changes);
}

void PrefabEditor::Hierarchy() {
    ImGui::SeparatorText("Prefab");
    const auto draw = [&](auto&& self, std::size_t index) -> void {
        const auto& node = nodes_[index];
        const bool leaf =
            index + 1 == nodes_.size() || nodes_[index + 1].Entity.parent() != node.Entity;
        auto flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow;
        if (leaf)
            flags |= ImGuiTreeNodeFlags_Leaf;
        if (index == selected_)
            flags |= ImGuiTreeNodeFlags_Selected;
        const auto label = index == 0 ? std::string(prefab_.get<PrefabSource>().Name)
                                      : std::string(node.Entity.name().c_str());
        const bool open = ImGui::TreeNodeEx(label.c_str(), flags);
        if (ImGui::IsItemClicked())
            selected_ = index;
        if (open) {
            for (auto i = index + 1; i < nodes_.size(); ++i)
                if (nodes_[i].Entity.parent() == node.Entity)
                    self(self, i);
            ImGui::TreePop();
        }
    };
    draw(draw, 0);
}

void PrefabEditor::Inspector() {
    Dirty |= EditPrefabNode(prefab_.get<PrefabSource>(), nodes_[selected_], types_, assets_,
                            visual_.Reload);
}

bool EditPrefabNode(const PrefabSource& source, const PrefabNode& node, const SceneRegistry& types,
                    const std::filesystem::path& assets, bool& reload) {
    auto world = node.Entity.world();
    bool dirty = false;
    auto entity = node.Entity;
    ImGui::PushID(int(entity.id()));
    ImGui::TextUnformatted(!node.Path.empty() ? node.Path.c_str() : source.Name);
    for (const auto& type : types) {
        auto id = type.Id(world);
        bool optional =
            node.Path.empty() && (!source.Optional || source.Optional(world.entity(id)));
        if (!entity.owns(id)) {
            if (optional && ImGui::Button(("+ " + type.Name).c_str())) {
                entity.add(id);
                if (node.Defaults.contains(type.Name))
                    type.Write(entity, node.Defaults.at(type.Name));
                reload = dirty = true;
            }
            continue;
        }
        ImGui::PushID(type.Name.c_str());
        ImGui::SeparatorText(type.Name.c_str());
        auto fields = type.Read(entity);
        for (auto& [name, value] : fields) {
            ImGui::PushID(name.c_str());
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * .4f);
            bool changed = EditField(name, value);
            if (auto* path = std::get_if<std::string>(&value);
                path && name.ends_with("Path") && ImGui::BeginDragDropTarget()) {
                const auto* payload = ImGui::AcceptDragDropPayload(
                    name == "TexturePath" ? "TEXTURE_PATH" : "SLOP_PATH");
                if (payload) {
                    *path = std::filesystem::absolute(static_cast<const char*>(payload->Data))
                                .lexically_normal()
                                .lexically_relative(assets)
                                .generic_string();
                    changed = true;
                }
                ImGui::EndDragDropTarget();
            }
            if (changed) {
                type.Write(entity, {{name, value}});
                dirty = true;
                reload |= name.ends_with("Path") || name == "Loop";
            }
            if (node.Defaults.contains(type.Name)) {
                const auto& original = node.Defaults.at(type.Name).at(name);
                if (original != value) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Reset")) {
                        type.Write(entity, {{name, original}});
                        dirty = true;
                        reload |= name.ends_with("Path") || name == "Loop";
                    }
                }
            }
            ImGui::PopID();
        }
        if (optional && ImGui::SmallButton("Remove")) {
            entity.remove(id);
            reload = dirty = true;
        }
        ImGui::PopID();
    }
    ImGui::PopID();
    return dirty;
}

void PrefabVisual::Load(RenderContext& context, const PrefabNodes& nodes,
                        const std::filesystem::path& assets) {
    if (Reload) {
        Reload = false;
        Error.clear();
        layers_.clear();
        Duration = 0;
        HasLoop = false;
        try {
            const auto resolve = [&](const std::filesystem::path& path) {
                const auto file = std::filesystem::weakly_canonical(assets / path);
                auto relative = file.lexically_relative(std::filesystem::weakly_canonical(assets));
                if (relative.empty() || *relative.begin() == ".." ||
                    !std::filesystem::is_regular_file(file))
                    throw std::runtime_error("Expected a file inside project assets: " +
                                             path.string());
                return file;
            };
            for (const auto& node : nodes) {
                auto entity = node.Entity;
                if (entity.has<Rectangle2D>()) {
                    auto& layer = layers_[entity.id()];
                    if (auto* text = entity.try_get<Text2D>(); text && !text->FontPath.empty())
                        layer.Typeface =
                            &context.Assets.LoadFont(resolve(text->FontPath), preview_font_height,
                                                     {.PixelMetrics = true, .LightOnDark = true});
                }
                if (auto* sprite = entity.try_get<Sprite2D>()) {
                    auto& layer = layers_[entity.id()];
                    if (!sprite->TexturePath.empty())
                        layer.Image = &context.Assets.LoadSprite(resolve(sprite->TexturePath));
                }
                if (auto* effect = entity.try_get<SpriteEffect2D>()) {
                    // An effect node animates its parent sprite, leaving siblings stationary.
                    auto target = entity.has<Sprite2D>() ? entity : entity.parent();
                    auto& layer = layers_[target.id()];
                    layer.PixelsPerUnit = effect->PixelsPerUnit;
                    if (!effect->AnimationPath.empty()) {
                        layer.Clip.emplace(LoadAnimationClip(resolve(effect->AnimationPath)));
                        layer.Loop = effect->Loop && layer.Clip->Duration > 0;
                        HasLoop |= layer.Loop;
                        Duration = std::max(Duration, float(layer.Clip->Duration));
                    }
                    if (!effect->ParticlePath.empty()) {
                        layer.Particles = LoadParticle2D(resolve(effect->ParticlePath));
                        Duration = std::max(Duration, layer.Particles->Duration);
                    }
                }
            }
        } catch (const std::exception& e) {
            Error = e.what();
        }
    }
}

namespace {
glm::vec2 Offset(const PrefabNode& node, flecs::entity root) {
    glm::vec2 result{};
    for (auto e = node.Entity; e; e = e.parent()) {
        if (auto* offset = e.try_get<Offset2D>())
            result += offset->Position;
        if (e == root)
            break;
    }
    return result;
}

float HalfHeight(const PrefabNode& node, const Sprite2D& sprite, flecs::entity root) {
    // Panel layers are centered. Character layers keep their feet fixed when resized.
    if (root.has<Rectangle2D>())
        return sprite.Size.y * .5f;
    return (node.Defaults.contains("Sprite2D")
                ? std::get<glm::vec2>(node.Defaults.at("Sprite2D").at("Size")).y
                : sprite.Size.y) *
           .5f;
}
} // namespace

bool PrefabVisual::Hit(const PrefabNodes& nodes, glm::vec2 point) {
    for (const auto& node : nodes) {
        auto local = point - Offset(node, nodes.front().Entity);
        if (auto* rect = node.Entity.try_get<Rectangle2D>();
            rect && glm::all(glm::lessThanEqual(glm::abs(local), rect->Size * .5f)))
            return true;
        if (auto* sprite = node.Entity.try_get<Sprite2D>()) {
            local.y -= HalfHeight(node, *sprite, nodes.front().Entity) - sprite->Size.y * .5f;
            if (sprite->Color.a > 0 &&
                glm::all(glm::lessThanEqual(glm::abs(local), sprite->Size * .5f)))
                return true;
        }
    }
    return false;
}

void PrefabVisual::Draw(Canvas2D& canvas, const PrefabNodes& nodes, glm::vec2 origin,
                        float time) const {
    for (const auto& node : nodes) {
        const auto entity = node.Entity;
        auto center = origin + Offset(node, nodes.front().Entity);
        if (auto* rect = entity.try_get<Rectangle2D>(); rect && entity == nodes.front().Entity) {
            const auto model = glm::translate(glm::mat4(1), {center.x, -center.y, 0.f});
            auto* style = entity.try_get<ButtonStyle>();
            auto* button = entity.try_get<Button>();
            UIRenderSystem(canvas).DrawPanel(entity, button && style ? style->Resolve(*rect, *button) : *rect, model);
            auto* font = layers_.at(entity.id()).Typeface;
            if (auto* text = entity.try_get<Text2D>();
                font && text && !text->Text.empty() && text->Size > 0)
                DrawPreviewText(canvas, *text, *font, model, text->Color);
        }
        if (auto* bar = entity.try_get<Bar2D>()) {
            auto origin = center - bar->Size * .5f;
            canvas.FillRect(origin - 1.f, bar->Size + 2.f, {.01f, .01f, .01f, 1});
            canvas.FillRect(origin, bar->Size, bar->Color);
        }
        const auto* sprite = entity.try_get<Sprite2D>();
        if (!sprite || sprite->Color.a <= 0)
            continue;
        const auto& layer = layers_.at(entity.id());
        const auto first = canvas.GetScene().SpriteItems.size();
        const auto feet = center + glm::vec2{0, HalfHeight(node, *sprite, nodes.front().Entity)};
        canvas.DrawSprite(layer.Image ? *layer.Image : Sprite{},
                          feet - sprite->Size * glm::vec2{.5f, 1.f}, sprite->Size, sprite->Color);
        if (time < 0)
            continue;
        if (layer.Clip && (layer.Loop || time < layer.Clip->Duration)) {
            const auto clip_time = layer.Loop ? std::fmod(time, layer.Clip->Duration) : time;
            glm::vec2 scale{1};
            float lift = 0;
            for (const auto& track : layer.Clip->Tracks) {
                if (auto* t = std::get_if<AnimationTrack<glm::vec3>>(&track);
                    t && t->GetPath() == "Transform.Scale")
                    scale = glm::vec2(t->Sample(clip_time));
                if (auto* t = std::get_if<AnimationTrack<float>>(&track);
                    t && t->GetPath() == "Transform.Position.y")
                    lift = t->Sample(clip_time) * layer.PixelsPerUnit;
            }
            canvas.TransformSprites(first, feet, scale, 0, {0, -lift});
        }
        if (layer.Particles && time < layer.Particles->Duration) {
            const auto& particles = *layer.Particles;
            for (int i = 0; i < std::min(100000, particles.Count); ++i) {
                const auto frame =
                    ParticleSystem2D::Sample(particles, feet, i, time / particles.Duration);
                canvas.DrawSprite(frame.Sprite, frame.Position, frame.Size, frame.Color);
            }
        }
    }
}

void PrefabEditor::DrawSprite(RenderContext& context, CommandBuffer& commands) {
    if (visual_.Reload) {
        playing_ = false;
        visual_.Load(context, nodes_, assets_);
    }
    if (!visual_.Error.empty()) {
        ImGui::TextWrapped("%s", visual_.Error.c_str());
        if (ImGui::Button("Retry"))
            visual_.Reload = true;
        return;
    }

    if (visual_.Empty())
        return;
    if (visual_.Duration > 0) {
        const bool stop = playing_ && visual_.HasLoop;
        if (ImGui::Button(stop ? "Stop effect" : "Play effect")) {
            playing_ = !stop;
            time_ = 0;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Drop assets onto the path fields in Inspector");
    }
    auto size = ImGui::GetContentRegionAvail();
    size.y = std::min(size.y * .68f, size.x);
    if (size.x < 2 || size.y < 2)
        return;
    const auto& io = ImGui::GetIO();
    const auto width = std::max(1u, unsigned(size.x * io.DisplayFramebufferScale.x));
    const auto height = std::max(1u, unsigned(size.y * io.DisplayFramebufferScale.y));
    if (!target_)
        sprites_.Init(context, TextureFormat::RGBA8_SRGB);
    if (!target_ || target_->GetWidth() != width || target_->GetHeight() != height)
        target_ = context.Device.CreateTexture(
            {width, height, TextureFormat::RGBA8_SRGB,
             TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});

    float extent = 1;
    for (const auto& node : nodes_) {
        if (auto it = node.Defaults.find("Sprite2D"); it != node.Defaults.end()) {
            auto base = std::get<glm::vec2>(it->second.at("Size"));
            extent = std::max({extent, base.x, base.y});
        }
    }
    if (auto* rect = prefab_.try_get<Rectangle2D>())
        extent = .65f * std::max({.01f, rect->Size.x * height / width, rect->Size.y});
    Canvas2D canvas({2 * extent * width / height, 2 * extent});
    canvas.Begin({int(width), int(height)});
    visual_.Draw(canvas, nodes_, canvas.GetLogicalSize() * .5f, playing_ ? time_ : -1.f);
    if (playing_) {
        time_ += io.DeltaTime;
        playing_ = visual_.HasLoop || time_ < visual_.Duration;
    }
    context.Assets.UploadPending();
    sprites_.Render(context, commands, canvas.GetScene(), canvas.GetCamera(),
                    {.Texture = target_.get(), .ClearColor = {.028f, .045f, .074f, 1}});
    ImGui::Image(ImGuiLayer::PreviewImage(*target_), size);
}

void PrefabEditor::Preview(RenderContext& context, CommandBuffer& commands) {
    const auto source = prefab_.get<PrefabSource>();
    ImGui::SeparatorText(source.Name);
    ImGui::TextDisabled("%s", source.Asset);
    ImGui::Spacing();

    PrefabOverrides changes;
    try {
        changes = CapturePrefabOverrides(nodes_, types_);
    } catch (const std::exception& e) {
        ImGui::TextWrapped("%s", e.what());
        return;
    }
    DrawSprite(context, commands);
    ImGui::SeparatorText("Overrides");
    if (changes.Components.empty() && changes.Children.empty())
        ImGui::TextDisabled("Using C++ defaults");
    for (const auto& [path, components] : changes.Children)
        for (const auto& [name, fields] : components)
            if (fields)
                for (const auto& [field, value] : *fields)
                    ImGui::BulletText("%s/%s.%s", path.c_str(), name.c_str(), field.c_str());
    for (const auto& [name, fields] : changes.Components) {
        if (!fields)
            ImGui::BulletText("Removed %s", name.c_str());
        else if (!nodes_.front().Defaults.contains(name))
            ImGui::BulletText("Added %s", name.c_str());
        else
            for (const auto& [field, value] : *fields)
                ImGui::BulletText("%s.%s", name.c_str(), field.c_str());
    }
}
} // namespace editor
