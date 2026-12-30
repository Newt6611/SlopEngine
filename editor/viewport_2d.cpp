#include "scene_editor.h"
#include "imgui_layer.h"

#include "engine/assets/asset_manager.h"
#include "engine/components/button_motion.h"
#include "engine/components/button_style.h"
#include "engine/components/control.h"
#include "engine/components/slider.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/particle_system_2d.h"
#include "engine/rhi/device.h"
#include "engine/systems/ui_layout_system.h"
#include "engine/systems/ui_render_system.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <imgui.h>

namespace editor {
using namespace slop;
namespace {
using Vec = glm::vec2;
constexpr Vec flip{1, -1};
constexpr float unit = 40.f;
ImVec2 Point(Vec v) { return {v.x, v.y}; }
Vec Position(flecs::entity e) { return Vec(e.get<Transform>().WorldMatrix[3]); }

// Controls use layout units and receive live pointer previews, including their children.
bool UsesPrefabLayers(const PrefabNodes* nodes) {
    if (!nodes)
        return false;
    const auto root = nodes->front().Entity;
    return !root.has<Rectangle2D>() || (nodes->size() > 1 && !root.has<Control>());
}

bool Hit(flecs::entity e, Vec world, float pixels, const PrefabNodes* nodes) {
    Vec delta = world - Position(e);
    if (glm::length(delta) * pixels <= 9)
        return true;
    auto* sprite = e.try_get<Sprite2D>();
    auto* line = e.try_get<Line2D>();
    auto* circle = e.try_get<Circle2D>();
    auto* rect = e.try_get<Rectangle2D>();
    if (e.has<Slider>() && e.has<Control>())
        return glm::all(glm::lessThanEqual(glm::abs(delta) * unit, e.get<Control>().Size * .5f));
    if (!sprite && !nodes && !line && !circle && !rect)
        return false;
    glm::mat2 basis(e.get<Transform>().WorldMatrix);
    if (std::abs(glm::determinant(basis)) < 1e-8f)
        return false;
    auto local = glm::inverse(basis) * delta;
    if (UsesPrefabLayers(nodes))
        return PrefabVisual::Hit(*nodes, local * flip * unit);
    if (rect && rect->Size.x > 0 && rect->Size.y > 0) {
        const Vec half = rect->Size * .5f;
        const float radius = std::clamp(rect->CornerRadius, 0.f, std::min(half.x, half.y));
        const Vec corner = glm::abs(local) - half + radius;
        if (glm::length(glm::max(corner, Vec(0))) <= radius)
            return true;
    }
    if (circle && circle->Radius > 0 && circle->Thickness >= 0) {
        const auto radius = glm::length(local);
        if (radius <= circle->Radius &&
            (circle->Thickness == 0 || radius >= circle->Radius - circle->Thickness))
            return true;
    }
    if (line && line->Thickness > 0 && line->From != line->To) {
        const auto axis = glm::normalize(line->To - line->From);
        const auto offset = local - line->From;
        const auto along = glm::dot(offset, axis);
        const auto normal = Vec{-axis.y, axis.x};
        const float tolerance = 3.f * glm::length(glm::transpose(glm::inverse(basis)) * normal) / pixels;
        if (along >= 0 && along <= glm::distance(line->From, line->To) &&
            std::abs(glm::dot(offset, normal)) <= line->Thickness * .5f + tolerance)
            return true;
    }
    return sprite && glm::all(glm::lessThanEqual(glm::abs(local), sprite->Size * .5f));
}

void Grid(Canvas2D& canvas, Vec origin, float pixels) {
    Vec size = canvas.GetLogicalSize();
    float step = pixels;
    while (step < 22)
        step *= 2;
    while (step > 80)
        step *= .5f;
    constexpr glm::vec4 line{.10f, .15f, .22f, .62f};
    for (float x = std::fmod(origin.x, step); x < size.x; x += step)
        canvas.DrawLine({x, 0}, {x, size.y}, line);
    for (float y = std::fmod(origin.y, step); y < size.y; y += step)
        canvas.DrawLine({0, y}, {size.x, y}, line);
    canvas.DrawLine({0, origin.y}, {size.x, origin.y}, {.58f, .21f, .25f, 1});
    canvas.DrawLine({origin.x, 0}, {origin.x, size.y}, {.16f, .48f, .37f, 1});
}
} // namespace

void SceneEditor::View2D(RenderContext& context, CommandBuffer& commands) {
    if (ImGui::Button(playing_ ? "Stop" : "Play")) {
        playing_ = !playing_;
        pressed_button_ = 0;
        playback_ = 0;
        dragging_ = {};
    }
    if (!playing_) {
        ImGui::SameLine();
        if (ImGui::Button("Reset view")) {
            center_ = {};
            pixels_ = unit;
        }
        ImGui::SameLine();
        if (ImGui::Button("Restart FX"))
            playback_ = 0;
        ImGui::SameLine();
        ImGui::TextDisabled("%.0f%%", pixels_ * 100 / unit);
    }
    auto area = ImGui::GetContentRegionAvail();
    Vec size{area.x, area.y};
    if (size.x < 2 || size.y < 2)
        return;
    flecs::entity camera;
    for (auto e : entities_)
        if (e.has<Camera2D>())
            camera = e;
    // Use logical canvas coordinates even while the editor is panned or zoomed.
    const Vec frame = camera ? camera.get<Camera2D>().Size : Camera2D{}.Size;
    const Vec camera_center = camera ? Position(camera) : Vec{};
    auto layout = [&] {
        UILayoutSystem::Arrange(world_, frame * unit);
        for (auto e : entities_) {
            const auto* control = e.try_get<Control>();
            const auto* rect = e.try_get<Rectangle2D>();
            if (!control || (!e.has<Slider>() && (!rect || rect->Size.x <= 0 || rect->Size.y <= 0)))
                continue;
            const Vec midpoint = control->Position + control->Size * .5f;
            const Vec position = camera_center + (midpoint / unit - frame * .5f) * flip;
            const Vec scale = e.has<Slider>() ? Vec(1) : control->Size / (rect->Size * unit);
            // Only the derived matrix changes. Saving preserves the authored transform.
            e.get_mut<Transform>().WorldMatrix = glm::scale(
                glm::translate(glm::mat4(1), glm::vec3(position, 0)), glm::vec3(scale, 1));
        }
    };
    layout();
    const auto cursor = ImGui::GetCursorScreenPos();
    Vec start{cursor.x, cursor.y};
    float pixels = pixels_;
    Vec center = center_;
    if (playing_) {
        center = camera_center;
        pixels = std::min(size.x / frame.x, size.y / frame.y);
        start += (size - frame * pixels) * .5f;
        size = frame * pixels;
        if (size.x < 1 || size.y < 1)
            return;
    }
    ImGui::InvisibleButton("##canvas", area,
                           ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    const auto& io = ImGui::GetIO();
    const bool pick = !playing_ && ImGui::IsItemClicked();
    Vec middle = start + size * .5f;
    // Preview interaction without mutating the authored Button or firing game callbacks.
    flecs::entity_t hovered_button = 0;
    if (playing_) {
        if (ImGui::IsItemHovered() && ImGui::IsMouseHoveringRect(Point(start), Point(start + size))) {
            const Vec point = center + (Vec{io.MousePos.x, io.MousePos.y} - middle) * flip / pixels;
            for (auto it = entities_.rbegin(); it != entities_.rend(); ++it) {
                const auto* button = it->try_get<Button>();
                const auto* rect = it->try_get<Rectangle2D>();
                if (!button || !rect || !IsSceneVisible(*it))
                    continue;
                const glm::mat2 basis(it->get<Transform>().WorldMatrix);
                if (std::abs(glm::determinant(basis)) < 1e-8f)
                    continue;
                const Vec local = glm::inverse(basis) * (point - Position(*it));
                if (glm::all(glm::lessThanEqual(glm::abs(local), rect->Size * .5f))) {
                    if (!button->Disabled)
                        hovered_button = it->id();
                    break;
                }
            }
        }
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left) || !ImGui::IsItemActive())
            pressed_button_ = 0;
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
            pressed_button_ = hovered_button;
    }
    if (!playing_) {
        Vec offset = (Vec{io.MousePos.x, io.MousePos.y} - middle) * flip;
        if (ImGui::IsItemHovered() && io.MouseWheel != 0) {
            pixels = std::clamp(pixels_ * std::pow(1.15f, io.MouseWheel), 3.f, 640.f);
            center_ += offset * (1 / pixels_ - 1 / pixels);
            pixels_ = pixels;
        }
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Middle))
            center_ -= Vec{io.MouseDelta.x, io.MouseDelta.y} * flip / pixels;
        center = center_;
        Vec world = center + offset / pixels;
        if (pick) {
            selected_ = {};
            part_ = 0;
            for (auto i = entities_.rbegin(); i != entities_.rend(); ++i) {
                auto it = instances_.find(i->id());
                const auto* nodes = it == instances_.end() ? nullptr : &it->second.Nodes;
                if (IsSceneVisible(*i) && Hit(*i, world, pixels, nodes)) {
                    selected_ = *i;
                    break;
                }
            }
            dragging_ = selected_;
            if (dragging_ && dragging_.has<Control>() && (dragging_.has<Rectangle2D>() || dragging_.has<Slider>()))
                dragging_ = {};
            if (dragging_)
                grab_ = world - Position(dragging_);
        }
        if (!ImGui::IsItemActive() || !ImGui::IsMouseDown(0))
            dragging_ = {};
        if (dragging_ && ImGui::IsMouseDragging(0)) {
            auto parent = dragging_.parent();
            glm::mat2 basis =
                parent ? glm::mat2(parent.get<Transform>().WorldMatrix) : glm::mat2(1);
            if (std::abs(glm::determinant(basis)) > 1e-8f) {
                auto delta = glm::inverse(basis) * (world - grab_ - Position(dragging_));
                auto& t = dragging_.get_mut<Transform>();
                t.Position += glm::vec3(delta, 0);
                dragging_.modified<Transform>();
                Dirty = true;
                RunFrame(world_, 0);
                layout();
            }
        }
    }
    Vec origin = size * .5f - center * flip * pixels;
    auto screen = [&](Vec world) { return Point(start + origin + world * flip * pixels); };
    const auto scale = io.DisplayFramebufferScale;
    unsigned w = std::max(1u, unsigned(size.x * scale.x)),
             h = std::max(1u, unsigned(size.y * scale.y));
    if (!target_)
        sprites_.Init(context, TextureFormat::RGBA8_SRGB);
    if (!target_ || target_->GetWidth() != w || target_->GetHeight() != h)
        target_ = context.Device.CreateTexture(
            {w, h, TextureFormat::RGBA8_SRGB,
             TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});
    Canvas2D canvas(size);
    canvas.Begin({int(w), int(h)});
    if (!playing_)
        Grid(canvas, origin, pixels);
    auto view = glm::scale(glm::translate(glm::mat4(1), glm::vec3(origin * flip, 0)),
                           glm::vec3(pixels, pixels, 1));
    int remaining = 100000;
    bool limited = false;
    auto load_image = [&](const std::string& path) -> const Sprite* {
        if (path.empty())
            return nullptr;
        auto [it, added] = textures_.try_emplace(path, nullptr);
        if (added) {
            const auto root = assets_.empty() ? std::filesystem::current_path() : assets_;
            std::error_code ec;
            if (std::filesystem::is_regular_file(root / path, ec)) {
                try {
                    it->second = &context.Assets.LoadSprite(root / path);
                } catch (const log::FatalError&) { /* Inspector offers Retry. */ }
            }
        }
        return it->second;
    };
    if (pick) {
        if (!picking_)
            picking_.emplace(context);
        picking_->Begin();
    }
    for (auto e : entities_) {
        if (!IsSceneVisible(e))
            continue;
        if (pick)
            picking_->Track(e, canvas.GetScene().SpriteItems.size());
        auto model = view * e.get<Transform>().WorldMatrix;
        if (e.has<Slider>() && e.has<Control>()) {
            auto rect = e.get<Control>();
            rect.Position = -rect.Size * .5f;
            const auto first = canvas.GetScene().SpriteItems.size();
            UIRenderSystem::DrawSlider(canvas, rect, e.get<Slider>());
            canvas.TransformSprites(first, glm::scale(model, glm::vec3(1 / unit, 1 / unit, 1)));
            continue;
        }
        if (auto it = instances_.find(e.id());
            it != instances_.end() && UsesPrefabLayers(&it->second.Nodes)) {
            auto& instance = it->second;
            instance.Visual.Load(context, instance.Nodes, assets_);
            if (instance.Visual.Error.empty()) {
                const auto first = canvas.GetScene().SpriteItems.size();
                instance.Visual.Draw(canvas, instance.Nodes, {}, float(playback_));
                canvas.TransformSprites(first, glm::scale(model, glm::vec3(1 / unit, 1 / unit, 1)));
            }
            continue;
        }
        Button preview;
        const auto* button = e.try_get<Button>();
        if (button) {
            preview.Disabled = button->Disabled;
            preview.Hovered = hovered_button == e.id();
            preview.Down = pressed_button_ == e.id();
            if (auto* motion = e.try_get_mut<ButtonMotion>()) {
                if (playing_)
                    motion->Advance(preview, io.DeltaTime);
                else
                    motion->CurrentY = 0;
                model = glm::translate(model, glm::vec3(0, motion->CurrentY, 0));
            }
        }
        if (auto* sprite = e.try_get<Sprite2D>()) {
            const auto* image = load_image(sprite->TexturePath);
            auto first = canvas.GetScene().SpriteItems.size();
            canvas.DrawSprite(image ? *image : Sprite{}, -sprite->Size * .5f, sprite->Size,
                              sprite->Color);
            canvas.TransformSprites(first, model);
        }
        if (auto* rect = e.try_get<Rectangle2D>()) {
            auto* style = e.try_get<ButtonStyle>();
            UIRenderSystem(canvas).DrawPanel(e, button && style ? style->Resolve(*rect, preview) : *rect, model);
            e.children([&](flecs::entity child) {
                const auto* sprite = child.try_get<Sprite2D>();
                const auto* offset = child.try_get<Offset2D>();
                if (!sprite || !offset || sprite->Color.a <= 0)
                    return;
                if (auto* image = load_image(sprite->TexturePath)) {
                    const auto first = canvas.GetScene().SpriteItems.size();
                    canvas.DrawSprite(*image, offset->Position - sprite->Size * .5f, sprite->Size,
                                      sprite->Color);
                    canvas.TransformSprites(first, model);
                }
            });
        }
        if (auto* line = e.try_get<Line2D>())
            canvas.DrawLine(*line, model);
        if (auto* circle = e.try_get<Circle2D>())
            canvas.DrawCircle(*circle, model);
        if (auto* text = e.try_get<Text2D>();
            text && !text->Text.empty() && text->Size > 0 && !text->FontPath.empty()) {
            auto [it, added] = fonts_.try_emplace(text->FontPath, nullptr);
            if (added) {
                auto path =
                    (assets_.empty() ? std::filesystem::current_path() : assets_) / text->FontPath;
                try {
                    it->second = &context.Assets.LoadFont(
                        path, preview_font_height, {.PixelMetrics = true, .LightOnDark = true});
                } catch (const log::FatalError&) {
                    // The inspector offers a retry after the file is fixed.
                }
            }
            if (auto* font = it->second) {
                const auto* style = e.try_get<ButtonStyle>();
                const auto color = button && style ? style->ResolveTextColor(*text, preview) : text->Color;
                DrawPreviewText(canvas, *text, *font, model, color);
            }
        }
        if (auto* emitter = e.try_get<ParticleEmitter2D>()) {
            const auto& p = emitter->Particle;
            if (!p.Loop && playback_ >= p.Duration)
                continue;
            const int count = std::min(remaining, p.Count);
            limited |= count < p.Count;
            remaining -= count;
            float age = float(std::fmod(playback_, p.Duration) / p.Duration);
            auto first = canvas.GetScene().SpriteItems.size();
            for (int i = 0; i < count; ++i) {
                auto frame = ParticleSystem2D::Sample(p, {}, i, age);
                canvas.DrawSprite(frame.Sprite, frame.Position, frame.Size, frame.Color);
            }
            canvas.TransformSprites(first, glm::scale(model, glm::vec3(1 / unit, 1 / unit, 1)));
        }
    }
    context.Assets.UploadPending();
    sprites_.Render(context, commands, canvas.GetScene(), canvas.GetCamera(),
                    {.Texture = target_.get(), .ClearColor = {.028f, .045f, .074f, 1}});
    if (pick)
        picking_->Render(context, commands, sprites_, canvas.GetScene(), canvas.GetCamera(), {w, h});
    auto* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(Point(start), Point(start + size), true);
    draw->AddImage(ImGuiLayer::PreviewImage(*target_), Point(start), Point(start + size));
    if (limited)
        draw->AddText(Point(start + Vec{12, 10}), IM_COL32_WHITE,
                      "Preview limited to 100,000 particles");
    if (!playing_) {
        constexpr auto accent = IM_COL32(71, 234, 183, 255);
        if (camera) {
            Vec half = camera.get<Camera2D>().Size * flip * .5f;
            auto a = screen(Position(camera) - half);
            draw->AddRect(a, screen(Position(camera) + half), IM_COL32(98, 166, 247, 255), 0, 2.f);
            draw->AddText({a.x + 6, a.y + 5}, IM_COL32(98, 166, 247, 255), "Camera2D");
        }
        for (auto e : entities_) {
            if (!IsSceneVisible(e))
                continue;
            auto pos = screen(Position(e));
            if (e == selected_) {
                auto outline = [&](Vec extent) {
                    auto corner = [&](float x, float y) {
                        return screen(Vec(e.get<Transform>().WorldMatrix *
                                          glm::vec4(extent * Vec{x, y}, 0, 1)));
                    };
                    draw->AddQuad(corner(-.5f, -.5f), corner(.5f, -.5f), corner(.5f, .5f),
                                  corner(-.5f, .5f), accent, 2);
                };
                if (auto* sprite = e.try_get<Sprite2D>())
                    outline(sprite->Size);
                if (auto* rect = e.try_get<Rectangle2D>())
                    outline(rect->Size);
                if (auto* line = e.try_get<Line2D>()) {
                    for (auto point : {line->From, line->To}) {
                        const auto end = e.get<Transform>().WorldMatrix * glm::vec4(point, 0, 1);
                        draw->AddCircle(screen(Vec(end)), 4, accent, 12, 2);
                    }
                }
                if (auto* circle = e.try_get<Circle2D>(); circle && circle->Radius > 0) {
                    for (auto point : {Vec{1, 0}, Vec{-1, 0}, Vec{0, 1}, Vec{0, -1}}) {
                        const auto edge = glm::vec4(point * circle->Radius, 0, 1);
                        draw->AddCircle(screen(Vec(e.get<Transform>().WorldMatrix * edge)), 4,
                                        accent, 12, 2);
                    }
                }
                draw->AddCircle(pos, 8, accent, 16, 2);
            }
            draw->AddCircleFilled(pos, 3, e == selected_ ? accent : IM_COL32_WHITE);
        }
        draw->AddText(Point(start + Vec{10, size.y - 24}), IM_COL32(179, 198, 220, 255),
                      entities_.empty() ? "+ Entity in Hierarchy to start"
                                        : "Drag to move    Middle-drag to pan    Wheel to zoom");
    }
    draw->PopClipRect();
}
} // namespace editor
