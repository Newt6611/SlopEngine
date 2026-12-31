#include "scene_editor.h"
#include "imgui_layer.h"

#include "engine/app/play_session_2d.h"
#include "engine/assets/asset_manager.h"
#include "engine/components/button_motion.h"
#include "engine/components/button_style.h"
#include "engine/components/control.h"
#include "engine/components/scene_3d.h"
#include "engine/components/slider.h"
#include "engine/components/sprite_renderer.h"
#include "engine/core/logger.h"
#include "engine/ecs/pipeline.h"
#include "engine/modules/modules.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/particle_system_2d.h"
#include "engine/renderer/render_pipeline_2d.h"
#include "engine/rhi/device.h"
#include "engine/systems/ui_layout_system.h"
#include "engine/systems/ui_render_system.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>
#include <ImGuizmo.h>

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

void SceneEditor::GizmoShortcuts() {
    const auto& io = ImGui::GetIO();
    if (!io.WantTextInput && !ImGui::IsAnyItemActive() && !ImGuizmo::IsUsing() &&
        (ImGui::IsWindowFocused() || ImGui::IsWindowHovered())) {
        if (ImGui::IsKeyChordPressed(ImGuiKey_W))
            tool_ = GizmoTool::TRANSLATE;
        if (ImGui::IsKeyChordPressed(ImGuiKey_R))
            tool_ = GizmoTool::ROTATE;
        if (ImGui::IsKeyChordPressed(ImGuiKey_S))
            tool_ = GizmoTool::SCALE;
    }
}

void SceneEditor::Start2D(RenderContext& context) {
    auto& runtime = *runtime_;
    auto& world = runtime.World;
    world.import<TransformModule>();
    RegisterSceneComponents(world);
    if (game_.RegisterComponents)
        game_.RegisterComponents(world);
    if (game_.RegisterPrefabs) {
        RegisterPrefabComponents(world);
        game_.RegisterPrefabs(world);
    }
    auto snapshot = CaptureScene();
    runtime.Scene = snapshot.Instantiate(world, prefab_overrides_);
    if (runtime.Assets)
        world.emplace<PlaySession2D>(*startup_, *runtime.Assets, std::move(snapshot));
    for (auto e : runtime.Scene.Entities)
        if (e.has<Camera2D>() && IsSceneVisible(e))
            runtime.Camera = e;

    const auto frame = runtime.Camera ? runtime.Camera.get<Camera2D>().Size : Camera2D{}.Size;
    auto& canvas = runtime.Canvas.emplace(frame * unit);
    world.emplace<UIResources>(canvas, &runtime.Input);
    world.emplace<ParticleResources>(canvas);
    world.import<AnimationModule>();
    world.import<UIModule>();
    world.import<ParticleModule>();
    if (game_.RegisterSystems)
        game_.RegisterSystems(world);

    world.system<const Sprite2D>().without<SpriteRenderer>().kind<phase::RenderExtract>().each(
        [this, &assets = context.Assets](flecs::iter& it, std::size_t i, const Sprite2D& sprite) {
            GuardCallback(it, [&] {
                if (auto* session = it.world().try_get<PlaySession2D>();
                    session && session->CanvasOnly)
                    return;
                const auto* image = sprite.TexturePath.empty()
                                        ? nullptr
                                        : &assets.LoadSprite(assets_ / sprite.TexturePath);
                it.entity(i).set<SpriteRenderer>(
                    {.Size = sprite.Size, .Color = sprite.Color, .Sprite = image});
            });
        });
    world.import<RenderModule>();
    if (game_.OnStart)
        game_.OnStart(world);

    std::unique_ptr<RenderPipeline> pipeline;
    if (auto* session = world.try_get_mut<PlaySession2D>())
        pipeline = std::move(session->Pipeline);
    if (!pipeline)
        pipeline = std::make_unique<RenderPipeline2D>();

    RenderContext viewport{context.Device, context.Swapchain,
                           runtime.Assets ? *runtime.Assets : context.Assets,
                           TextureFormat::RGBA8_SRGB};
    runtime.Renderer.emplace(viewport, std::move(pipeline));
}

void SceneEditor::Play2D(RenderContext& context, CommandBuffer& commands) {
    auto& runtime = *runtime_;
    const auto frame = runtime.Canvas->GetLogicalSize();
    const auto area = ImGui::GetContentRegionAvail();
    if (area.x < 1 || area.y < 1)
        return;
    const Vec size = frame * std::min(area.x / frame.x, area.y / frame.y);
    const auto pos = ImGui::GetCursorScreenPos();
    ImGui::SetCursorScreenPos({pos.x + (area.x - size.x) / 2, pos.y + (area.y - size.y) / 2});
    const glm::uvec2 pixels = UpdateRuntime(Point(size));
    const auto* session = runtime.World.try_get<PlaySession2D>();
    if (session && session->QuitRequested) {
        ImGui::Dummy(Point(size));
        runtime_.reset();
        return;
    }
    auto& target = runtime.Target;
    if (!target || target->GetWidth() != pixels.x || target->GetHeight() != pixels.y)
        target = context.Device.CreateTexture(
            {pixels.x, pixels.y, TextureFormat::RGBA8_SRGB,
             TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});

    const auto& scene = runtime.World.get<RenderModule>().Rendering.GetScene();
    Camera camera;
    const auto e = runtime.Camera;
    const Vec center = e && e.is_alive() && e.has<Transform>() ? Position(e) : Vec{};
    camera.SetOrthographic(frame.y / unit, 0.f, 2.f);
    camera.SetPosition({center, 1.f});
    context.Assets.UploadPending();
    if (runtime.Assets)
        runtime.Assets->UploadPending();
    if (session && session->CanvasOnly)
        runtime.Renderer->RenderTo(commands, *target, runtime.Canvas->GetScene(),
                                   runtime.Canvas->GetCamera());
    else
        runtime.Renderer->RenderTo(commands, *target, scene, scene.View ? *scene.View : camera,
                                   &*runtime.Canvas);
    ImGui::Image(ImGuiLayer::PreviewImage(*target), Point(size));
}

void SceneEditor::View2D(RenderContext& context, CommandBuffer& commands) {
    // A 3D project still needs its camera and physics host when viewed from the 2D tab.
    if (!playing_ && (runtime_ || std::ranges::none_of(entities_, [](flecs::entity e) {
                          return e.has<Camera3D>();
                      }))) {
        try {
            RuntimeControls(context);
            if (runtime_) {
                Play2D(context, commands);
                return;
            }
        } catch (const std::exception& error) {
            runtime_.reset();
            runtime_error_ = error.what();
        }
        if (!runtime_error_.empty())
            ImGui::TextWrapped("%s", runtime_error_.c_str());
        else
            ImGui::SameLine();
    }
    if (ImGui::Button(playing_ ? "Stop" : "Preview")) {
        playing_ = !playing_;
        pressed_button_ = 0;
        playback_ = 0;
        CancelPick();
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
    const auto& io = ImGui::GetIO();
    const auto scale = io.DisplayFramebufferScale;
    unsigned w = std::max(1u, unsigned(size.x * scale.x)),
             h = std::max(1u, unsigned(size.y * scale.y));
    if (!target_)
        sprites_.Init(context, TextureFormat::RGBA8_SRGB);
    if (!target_ || target_->GetWidth() != w || target_->GetHeight() != h)
        target_ = context.Device.CreateTexture(
            {w, h, TextureFormat::RGBA8_SRGB,
             TextureUsageFlags::COLOR_TARGET | TextureUsageFlags::SAMPLED});
    auto* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(Point(start), Point(start + size), true);
    draw->AddImage(ImGuiLayer::PreviewImage(*target_), Point(start), Point(start + size));

    auto movable = [](flecs::entity e) {
        return e && !(e.has<Control>() && (e.has<Rectangle2D>() || e.has<Slider>()));
    };
    auto changed = [&](flecs::entity e, const Transform& before) {
        TransformChanged(e, before);
        RunFrame(world_, 0);
        layout();
    };
    auto move = [&](flecs::entity e, Vec world_delta) {
        const auto parent = e.parent();
        const glm::mat2 basis =
            parent ? glm::mat2(parent.get<Transform>().WorldMatrix) : glm::mat2(1);
        if (std::abs(glm::determinant(basis)) <= 1e-8f)
            return;
        const auto before = e.get<Transform>();
        e.get_mut<Transform>().Position += glm::vec3(glm::inverse(basis) * world_delta, 0);
        changed(e, before);
    };

    if (!playing_)
        GizmoShortcuts();

    // Give the handles first chance to capture a click before the canvas button.
    bool using_gizmo = false;
    if (!playing_ && movable(selected_)) {
        const Vec half = size * .5f / pixels;
        const auto projection = glm::orthoRH_NO(-half.x, half.x, -half.y, half.y, .1f, 100.f);
        const auto camera_view = glm::translate(glm::mat4(1), glm::vec3(-center, -10.f));
        const auto position = Position(selected_);
        auto model = glm::translate(glm::mat4(1), glm::vec3(position, 0));
        ImGuizmo::SetDrawlist(draw);
        ImGuizmo::SetRect(start.x, start.y, size.x, size.y);
        ImGuizmo::SetOrthographic(true);
        auto operation = ImGuizmo::TRANSLATE_X | ImGuizmo::TRANSLATE_Y;
        if (tool_ == GizmoTool::ROTATE) {
            operation = ImGuizmo::ROTATE_Z;
        } else if (tool_ == GizmoTool::SCALE) {
            operation = ImGuizmo::SCALE_X | ImGuizmo::SCALE_Y;
            // Orient the handles in world space, without baking parent scale into local TRS.
            const auto& t = selected_.get<Transform>();
            model *= glm::mat4_cast(t.WorldRotation);
            // A collapsed axis still needs a direction for the handle.
            const auto extent = glm::max(glm::abs(Vec(t.Scale)), Vec(.001f));
            model = glm::scale(model, glm::vec3(extent, 1.f));
        }
        const auto mode = tool_ == GizmoTool::SCALE ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
        if (ImGuizmo::Manipulate(glm::value_ptr(camera_view), glm::value_ptr(projection),
                                 operation, mode, glm::value_ptr(model))) {
            const auto before = selected_.get<Transform>();
            if (tool_ == GizmoTool::TRANSLATE) {
                move(selected_, Vec(model[3]) - position);
            } else if (tool_ == GizmoTool::ROTATE) {
                auto& t = selected_.get_mut<Transform>();
                float angle = std::atan2(model[0].y, model[0].x);
                const auto parent = selected_.parent();
                if (parent && glm::determinant(glm::mat2(parent.get<Transform>().WorldMatrix)) < 0)
                    angle = -angle;
                t.Rotation = glm::normalize(glm::angleAxis(angle, glm::vec3(0, 0, 1)) * t.Rotation);
                changed(selected_, before);
            } else {
                auto& local = selected_.get_mut<Transform>().Scale;
                local.x = std::copysign(glm::length(glm::vec3(model[0])), local.x);
                local.y = std::copysign(glm::length(glm::vec3(model[1])), local.y);
                changed(selected_, before);
            }
        }
        using_gizmo = ImGuizmo::IsUsing();
        if (using_gizmo)
            CancelPick();
    }
    draw->PopClipRect();
    // ImGuizmo checks the previous frame's hovered item too. Leave the idle canvas
    // without an ImGui ID and capture only drags that start outside the handles.
    if (playing_ || (!using_gizmo && (ImGui::IsMouseDown(0) || ImGui::IsMouseDown(2))))
        ImGui::InvisibleButton("##canvas", area,
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle);
    else
        ImGui::Dummy(area);
    const bool pick = !playing_ && !using_gizmo && ImGui::IsItemClicked();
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
            CancelPick();
            pick_origin_ = world;
        } else if (auto result = picking_ ? picking_->Poll(world_) : std::nullopt) {
            selected_ = *result;
            if (!selected_ && pick_guide_ && pick_guide_.is_alive())
                selected_ = pick_guide_;
            part_ = 0;
            dragging_ = movable(selected_) ? selected_ : flecs::entity{};
            if (dragging_)
                grab_ = pick_origin_ - Position(dragging_);
        }
        if (!ImGui::IsItemActive() || !ImGui::IsMouseDown(0))
            dragging_ = {};
        if (dragging_ && ImGui::IsMouseDragging(0))
            move(dragging_, world - grab_ - Position(dragging_));
    }
    Vec origin = size * .5f - center * flip * pixels;
    auto screen = [&](Vec world) { return Point(start + origin + world * flip * pixels); };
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
    auto draw_entity = [&](flecs::entity e) {
        auto model = view * e.get<Transform>().WorldMatrix;
        if (e.has<Slider>() && e.has<Control>()) {
            auto rect = e.get<Control>();
            rect.Position = -rect.Size * .5f;
            const auto first = canvas.GetScene().SpriteItems.size();
            UIRenderSystem::DrawSlider(canvas, rect, e.get<Slider>());
            canvas.TransformSprites(first, glm::scale(model, glm::vec3(1 / unit, 1 / unit, 1)));
            return;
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
            return;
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
                return;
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
    };
    const bool outline = !playing_ && selected_;
    if (pick || outline) {
        if (!picking_)
            picking_.emplace(context);
        picking_->Begin();
        pick_guide_ = {};
    }
    for (auto e : entities_) {
        if (!IsSceneVisible(e))
            continue;
        const auto first = canvas.GetScene().SpriteItems.size();
        draw_entity(e);
        if (pick || outline) {
            if (canvas.GetScene().SpriteItems.size() != first)
                picking_->Track(e, first);
            // ImGui draws origin handles even for entities without any geometry.
            else if (pick && glm::length(pick_origin_ - Position(e)) * pixels <= 9)
                pick_guide_ = e;
        }
    }
    context.Assets.UploadPending();
    sprites_.Render(context, commands, canvas.GetScene(), canvas.GetCamera(),
                    {.Texture = target_.get(), .ClearColor = {.028f, .045f, .074f, 1}});
    if (pick || outline)
        picking_->Render(context, commands, sprites_, canvas.GetScene(), canvas.GetCamera(), {w, h});
    if (outline) {
        constexpr float outline_width = 2.f; // Logical pixels, independent of scene zoom.
        const int radius = std::clamp(int(std::round(outline_width * scale.x)), 1, 6);
        picking_->Outline(commands, *target_, selected_, radius);
    }
    if (pick) {
        const Vec uv = (Vec{io.MousePos.x, io.MousePos.y} - start) / size;
        const auto pixel = glm::clamp(uv * Vec(w, h), Vec(0), Vec(w - 1, h - 1));
        picking_->CopyPixel(context.Device, commands, glm::uvec2(pixel));
    }
    draw->PushClipRect(Point(start), Point(start + size), true);
    if (limited)
        draw->AddText(Point(start + Vec{12, 32}), IM_COL32_WHITE,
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
        const auto tool = tool_ == GizmoTool::TRANSLATE ? "[W] Translate" :
                          tool_ == GizmoTool::ROTATE ? "[R] Rotate" : "[S] Scale";
        draw->AddText(Point(start + Vec{10, 10}), accent, tool);
        draw->AddText(Point(start + Vec{10, size.y - 24}), IM_COL32(179, 198, 220, 255),
                      entities_.empty() ? "+ Entity in Hierarchy to start"
                                        : "W Translate    R Rotate    S Scale    Middle-drag to pan    Wheel to zoom");
    }
    draw->PopClipRect();
}
} // namespace editor
