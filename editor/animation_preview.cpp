#include "animation_editor.h"
#include "imgui_layer.h"

#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"
#include "engine/rhi/device.h"

#include <algorithm>
#include <cmath>
#include <string_view>

namespace editor {
using namespace slop;

void AnimationEditor::BuildPreview() {
    world_.import<RenderModule>();
    world_.import<AnimationModule>();
    preview_error_.clear();
    root_ = world_.entity().add<Transform>();
    targets_.clear();
    targets_[""] = root_;

    // Clips contain relative property paths, but no scene or sprite assets.
    for (const auto& variant : clip_->Tracks) {
        auto path = std::visit([](const auto& track) { return std::string_view(track.GetPath()); },
                               variant);
        auto target = root_;
        std::string prefix;
        while (path.contains('/')) {
            const auto slash = path.find('/');
            const std::string name(path.substr(0, slash));
            if (name.empty()) {
                preview_error_ = "Empty child name in animation path.";
                break;
            }
            const auto child = ecs_lookup_child(world_, target, name.c_str());
            target = child ? world_.entity(child)
                           : AddChild(target).set_name(name.c_str()).add<Transform>();
            prefix += name + "/";
            targets_[prefix] = target;
            path.remove_prefix(slash + 1);
        }
        if (!path.starts_with("Transform.") && !path.starts_with("SpriteRenderer.Color")) {
            preview_error_ = "Sprite preview supports Transform and SpriteRenderer.Color tracks.";
            continue;
        }
        if (path.starts_with("SpriteRenderer."))
            target.add<SpriteRenderer>();
    }
    // A transform-only parent moves its children without adding another visible quad.
    for (const auto& [path, entity] : targets_)
        if (GetChildren(entity).empty())
            entity.add<SpriteRenderer>();
    // Match the jump example's silhouette when the clip targets a body and shadow.
    const auto body = ecs_lookup_child(world_, root_, "Body");
    const auto shadow = ecs_lookup_child(world_, root_, "Shadow");
    if (body && shadow) {
        if (!target_)
            center_.y = 1.8f;
        auto actor = world_.entity(body);
        actor.ensure<SpriteRenderer>().Size = glm::vec2{1.2f};
        for (float x : {-.23f, .23f}) {
            auto eye = AddChild(actor);
            eye.ensure<Transform>().Position = {x, .08f, 0};
            auto& sprite = eye.ensure<SpriteRenderer>();
            sprite.Size = glm::vec2{.13f, .27f};
            sprite.Color = {.01f, .01f, .04f, 1};
            sprite.Sorting = 1;
        }
        auto& strip = world_.entity(shadow).ensure<SpriteRenderer>();
        strip.Size = glm::vec2{1, .08f};
        strip.Color = {.08f, .95f, .72f, 1};
        strip.Sorting = -1;
    }
    root_.emplace<AnimationPlayer>(library_);
}

void AnimationEditor::UpdatePreview(float delta) {
    if (preview_error_.empty()) {
        try {
            RunFrame(world_, delta);
        } catch (const log::FatalError& e) {
            preview_error_ = e.what();
        }
    } else {
        Player().Advance(delta);
    }
}

void AnimationEditor::DrawPreview(RenderContext& context, CommandBuffer& commands) {
    const auto& io = ImGui::GetIO();
    if (!preview_error_.empty()) {
        ImGui::TextWrapped("Preview unavailable: %s", preview_error_.c_str());
        return;
    }

    ImGui::SeparatorText("Sprite preview");
    const auto size = ImGui::GetContentRegionAvail();
    if (size.x < 2 || size.y < 2)
        return;
    const auto width = std::max(1u, unsigned(size.x * io.DisplayFramebufferScale.x));
    const auto height = std::max(1u, unsigned(size.y * io.DisplayFramebufferScale.y));
    if (!target_)
        sprites_.Init(context, TextureFormat::RGBA8_SRGB);
    if (!target_ || target_->GetWidth() != width || target_->GetHeight() != height)
        target_ = context.Device.CreateTexture(
            {width, height, TextureFormat::RGBA8_SRGB,
             TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});
    const auto start = ImGui::GetCursorScreenPos();
    ImGui::Image(ImGuiLayer::PreviewImage(*target_), size);
    if (ImGui::IsItemHovered()) {
        view_height_ = std::clamp(view_height_ * std::pow(1.15f, -io.MouseWheel), .05f, 10000.f);
        if (ImGui::IsMouseDragging(ImGuiMouseButton_Middle))
            center_ += glm::vec2{-io.MouseDelta.x, io.MouseDelta.y} * (view_height_ / size.y);
    }
    ImGui::GetWindowDrawList()->AddText({start.x + 10, start.y + 8},
                                        ImGui::GetColorU32(ImGuiCol_TextDisabled),
                                        "Wheel to zoom   /   Middle-drag to pan");

    Camera camera;
    camera.SetOrthographic(view_height_, .1f, 200);
    camera.SetPosition({center_, 100});
    const auto& scene = world_.get<RenderModule>().Rendering.GetScene();
    sprites_.Render(context, commands, scene, camera,
                    {.Texture = target_.get(), .ClearColor = {.006f, .012f, .025f, 1.f}});
}
} // namespace editor
