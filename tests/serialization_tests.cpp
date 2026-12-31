#include "engine/components/animation_player.h"
#include "engine/components/button_motion.h"
#include "engine/components/transform.h"
#include "engine/ecs/pipeline.h"
#include "engine/components/button_style.h"
#include "engine/components/control.h"
#include "engine/components/dropdown.h"
#include "engine/components/slider.h"
#include "engine/components/light.h"
#include "engine/components/stack_layout.h"
#include "engine/components/ui_image.h"
#include "engine/core/logger.h"
#include "engine/localization/localization.h"
#include "engine/modules/modules.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/particle_system_2d.h"
#include "engine/serialization/animation_serializer.h"
#include "engine/serialization/particle_serializer.h"
#include "engine/serialization/slop_file.h"

#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace sample_game {
struct Knight {};
struct CameraShake {
    float Strength = 1;
    float Duration = .25f;
    std::string Label;
};
namespace other {
struct CameraShake {
    std::string Label;
    float Strength = 0;
    float Duration = .75f;
};
} // namespace other
struct Stats {
    int HitPoints = 16;
    int IncomingDamage = 0;
};
struct Runtime {};
} // namespace sample_game

namespace {
using namespace slop;

void Check(bool ok, const char* message) {
    if (!ok)
        throw std::runtime_error(message);
}

template <class Error> void ExpectFailure(auto operation) {
    try {
        operation();
    } catch (const Error&) {
        return;
    }
    throw std::runtime_error("Expected invalid data to be rejected");
}

void YamlScene(const std::filesystem::path& path) {
    std::ofstream(path) << R"(version: 1
type: scene
name: "Shop: 升級"
data:
  entities:
    - id: hero
      prefab: Knight
      components:
        Transform:
          position: [2, 3, 0] # scale and rotation use engine defaults
    - id: label
      parent: hero
      components:
        Text2D:
          Text: "Price: 5 #1"
        Sprite2D: {}
)";
    const auto scene = std::get<SceneDefinition>(LoadSlopFile(path));
    const auto& hero = scene.Entities.at(0);
    Check(hero.Name == "hero" && hero.Prefab->Name == "Knight" &&
              hero.Local.Scale == glm::vec3(1) && hero.Local.Rotation.w == 1,
          "YAML prefab shorthand and transform defaults");
    SaveScene(path, scene);
    std::ifstream input(path);
    const std::string text(std::istreambuf_iterator<char>{input}, {});
    Check(text.starts_with("version: 1") && text.contains("position: [2, 3, 0]") &&
              text.contains("prefab: Knight") && !text.contains("rotation:") &&
              !text.contains("scale:"), "Write compact YAML scenes");
    const auto copy = std::get<SceneDefinition>(LoadSlopFile(path));
    const auto& label = copy.Entities.at(1);
    Check(copy.Name == scene.Name && label.Sprite->Color == glm::vec4(1) &&
              std::get<std::string>(label.Components.at("Text2D").at("Text")) == "Price: 5 #1",
          "YAML strings and empty components round trip");

    for (auto extra : {"version: 1", "---\nversion: 1", "data: {entities: []}"}) {
        std::ofstream(path) << text << extra << '\n';
        ExpectFailure<std::runtime_error>([&] { (void)LoadSlopFile(path); });
    }
}

void AnimationFile(const std::filesystem::path& path) {
    const AnimationClip original({
        AnimationTrack<float>("Body/Glow.Strength", {{0, 0, Interpolation::STEP}, {.75, 1}}),
        AnimationTrack<glm::vec2>("UI.Size", {{0, {1, 3}}, {1, {3, 5}}}),
        AnimationTrack<glm::vec3>(
            "Body/Transform.Position",
            {{0, {0, 0, 0}, Interpolation::LINEAR, Easing::OUT_QUAD}, {1.0000000001, {2, 3, 4}}}),
        AnimationTrack<glm::vec4>("Sprite.Color", {{0, {1, .5f, .25f, 1}}, {1, {0, 0, 1, 0}}}),
        AnimationTrack<glm::quat>("角色/Transform.Rotation",
                                  {{0, {1, 0, 0, 0}}, {1, {0, 0, 1, 0}}}),
    }, {{.5, "PauseAudio", "Body/Speaker"},
        {0, "PlayAudio", ""}, {1, "StopAudio", ""},
        {1, "PlayAudioCue", "Body", {{"Cue", "audio/landing"}}},
        {1, "EmitParticles", "Body/Dust"}});
    SaveAnimationClip(path, original);
    Check(std::holds_alternative<AnimationClip>(LoadSlopFile(path)), "Clip dispatch");
    ExpectFailure<std::runtime_error>([&] { (void)LoadParticle2D(path); });
    const auto loaded = LoadAnimationClip(path);
    Check(loaded.Events.size() == 5 && loaded.Events[0].Type == "PlayAudio" &&
              loaded.Events[0].Target.empty() && loaded.Events[1].Time == .5 &&
              loaded.Events[1].Target == "Body/Speaker" &&
              loaded.Events[1].Type == "PauseAudio" &&
              loaded.Events[2].Type == "StopAudio" &&
              loaded.Events[3].Type == "PlayAudioCue" &&
              loaded.Events[3].Target == "Body" && loaded.Events[3].Data.at("Cue") == "audio/landing" &&
              loaded.Events[4].Type == "EmitParticles" &&
              loaded.Events[4].Target == "Body/Dust",
          "Preserve animation event times, types and relative paths");
    Check(loaded.Duration == original.Duration && loaded.Tracks.size() == original.Tracks.size(),
          "Clip duration or track count changed");
    for (std::size_t i = 0; i < original.Tracks.size(); ++i) {
        std::visit(
            [&]<class T>(const AnimationTrack<T>& before) {
                const auto& after = std::get<AnimationTrack<T>>(loaded.Tracks[i]);
                Check(before.GetPath() == after.GetPath(), "Track path changed");
                Check(before.GetKeys().size() == after.GetKeys().size(), "Missing keys");
                for (double t : {0., .25, .5, .75, 1., 2.})
                    Check(before.Sample(t) == after.Sample(t), "Animation sample changed");
            },
            original.Tracks[i]);
    }

    // Missing preview files must not prevent runtime playback or a Save As.
    namespace fs = std::filesystem;
    fs::path preview = "stale.png";
    (void)LoadSlopFile(path, &preview);
    Check(preview.empty(), "Legacy clip has a preview");
    const auto sprite = fs::absolute(path).parent_path() / "pieces" / "white king.png";
    SaveAnimationClip(path, original, sprite);
    Check(LoadAnimationClip(path).Duration == original.Duration, "Preview changed playback");
    (void)LoadSlopFile(path, &preview);
    Check(preview == sprite, "Wrong preview path");
    const auto folder = path.parent_path() / "copies";
    fs::create_directory(folder);
    const auto copy = folder / "copy.slop";
    SaveAnimationClip(copy, loaded, preview);
    preview.clear();
    (void)LoadSlopFile(copy, &preview);
    Check(preview == sprite, "Save As lost the preview");
    {
        std::ifstream input(copy);
        const std::string text(std::istreambuf_iterator<char>{input}, {});
        Check(text.contains("../pieces/white king.png"), "Preview path was not rebased");
    }
    SaveAnimationClip(copy, loaded);
    (void)LoadSlopFile(copy, &preview);
    Check(preview.empty(), "Reset retained the preview");
    fs::remove(copy);
    fs::remove(folder);

    std::vector<Keyframe<float>> keys;
    for (auto curve : {Easing::LINEAR, Easing::IN_QUAD, Easing::OUT_QUAD, Easing::IN_OUT_QUAD,
                       Easing::IN_CUBIC, Easing::OUT_CUBIC, Easing::IN_OUT_CUBIC, Easing::IN_SINE,
                       Easing::OUT_SINE, Easing::IN_OUT_SINE, Easing::SMOOTHSTEP})
        keys.push_back({double(keys.size()), 1.f, Interpolation::LINEAR, curve});
    SaveAnimationClip(path, AnimationClip({AnimationTrack<float>("Glow.Strength", keys)}));
    const auto eased = LoadAnimationClip(path);
    const auto& round_trip = std::get<AnimationTrack<float>>(eased.Tracks.at(0)).GetKeys();
    Check(round_trip.size() == keys.size(), "Easing key count changed");
    for (std::size_t i = 0; i < keys.size(); ++i)
        Check(round_trip[i].Curve == keys[i].Curve, "Easing changed");

    // A hand-authored file checks quaternion order independently of the writer.
    const auto write = [&](std::string_view type, std::string_view keys) {
        std::ofstream(path)
            << R"({"version":1,"type":"animation_clip","data":{"tracks":[{"path":"Root.Rotation","type":")"
            << type << R"(","keys":[)" << keys << "]}]}}";
    };
    write("quat", R"({"time":0,"value":[0,0,0,1],"interpolation":"linear","easing":"linear"})");
    const auto rotation = LoadAnimationClip(path);
    Check(std::get<AnimationTrack<glm::quat>>(rotation.Tracks[0]).Sample(0).w == 1.f,
          "Quaternion order must be xyzw");

    const auto reject = [&](std::string_view type, std::string_view keys) {
        write(type, keys);
        ExpectFailure<std::runtime_error>([&] { (void)LoadAnimationClip(path); });
    };
    reject("unknown", "");
    reject("float", "");
    reject("vec3", R"({"time":0,"value":[1,2],"interpolation":"linear","easing":"linear"})");
    reject("quat", R"({"time":0,"value":[0,0,0,0],"interpolation":"linear","easing":"linear"})");
    reject("float", R"({"time":0,"value":1,"interpolation":"bad","easing":"linear"})");
    reject("float", R"({"time":0,"value":1,"interpolation":"step","easing":"bad"})");
    reject("float", R"({"time":1,"value":1,"interpolation":"linear","easing":"in_quad"},
                       {"time":1,"value":2,"interpolation":"linear","easing":"in_quad"})");

    SaveAnimationClip(path, original);
    const AnimationClip invalid({AnimationTrack<float>("Value", {{0, INFINITY}})});
    ExpectFailure<std::runtime_error>([&] { SaveAnimationClip(path, invalid); });
    Check(LoadAnimationClip(path).Duration == original.Duration, "Failed save replaced valid clip");
    for (auto marker : {"time: -1, event: PlayAudio", "time: 0, event: ''",
                        "time: 0, event: PlayAudioCue", "time: 0, event: PlayAudioCue, cue: ../hit",
                        "time: 0, event: PlayAudioCue, cue: audio/hit.slop",
                        "time: 0, event: PlayAudio, cue: audio/hit",
                        "time: 0, event: StopAudio, target: Body//Speaker"}) {
        std::ofstream(path) << R"(version: 1
type: animation_clip
data:
  tracks: [{type: float, path: Glow.Strength, keys: [{time: 1, value: 1}]}]
  events: [{)" << marker << "}]";
        ExpectFailure<std::runtime_error>([&] { (void)LoadAnimationClip(path); });
    }
}

void CustomEvents(const std::filesystem::path& path) {
    std::ofstream(path) << R"(version: 1
type: animation_clip
data:
  tracks: [{type: float, path: Transform.Position.x, keys: [{time: 1, value: 1}]}]
  events:
    - time: 0.5
      event: CameraShake
      data: {Strength: 5, Label: impact}
    - {time: 0.75, event: PlayAudioCue, cue: audio/hit}
)";
    const auto source = LoadAnimationClip(path);
    SaveAnimationClip(path, source);
    const auto clip = LoadAnimationClip(path);
    Check(clip.Events[1].Data.at("Cue") == "audio/hit", "Legacy cue path lost");
    AnimationLibrary library;
    library.AddClip("hit", clip);
    auto run = [&]<class T>(float default_duration) {
        flecs::world world;
        world.import<TransformModule>();
        world.import<AnimationModule>();
        world.component<T>()
            .member(&T::Strength, "Strength")
            .member(&T::Duration, "Duration")
            .member(&T::Label, "Label")
            .template add<AnimationEventTag>();
        int calls = 0;
        auto actor = world.entity().add<Transform>().emplace<AnimationPlayer>(library);
        actor.observe<T>([&](const T& shake) {
            if (shake.Strength == 5 && shake.Duration == default_duration && shake.Label == "impact")
                ++calls;
        });
        actor.get_mut<AnimationPlayer>().Play("hit", true);
        RunFrame(world, 1.5f);
        Check(calls == 2, "Custom event did not preserve world-specific type and defaults");
    };
    run.operator()<sample_game::CameraShake>(.25f);
    run.operator()<sample_game::other::CameraShake>(.75f);

    flecs::world world;
    world.import<TransformModule>();
    world.import<AnimationModule>();
    world.component<sample_game::CameraShake>()
        .member(&sample_game::CameraShake::Strength, "Strength");
    auto actor = world.entity().add<Transform>().emplace<AnimationPlayer>(library);
    actor.get_mut<AnimationPlayer>().Play("hit");
    ExpectFailure<log::FatalError>([&] { RunFrame(world, .5f); });
    world.component<sample_game::CameraShake>().add<AnimationEventTag>();
    // Label is still missing from this world's reflection.
    ExpectFailure<log::FatalError>([&] { RunFrame(world, .5f); });
}

void Translations(const std::filesystem::path& path) {
    Localization strings;
    strings.SetLanguage("zh");
    strings.SetFallback("en");
    std::ofstream(path) << R"({"fallback":"Hello","score":"Score"})";
    strings.Load(path, "en");
    std::ofstream(path) << R"({"s\u0063ore":"分數\n\"得分\"","empty":""})";
    strings.Load(path, "zh");
    Check(strings.Get("score") == "分數\n\"得分\"", "Escaped translation");
    Check(strings.Get("empty").empty(), "Empty translation");
    Check(strings.Get("fallback") == "Hello", "Fallback language");
    Check(strings.Get("missing") == "missing", "Missing key");
    const auto revision = strings.GetRevision();
    for (auto bad : {R"({"score":"new","bad":42})", R"({"score":"new"} {})", "[]", "{"}) {
        std::ofstream(path) << bad;
        ExpectFailure<log::FatalError>([&] { strings.Load(path, "zh"); });
        Check(strings.GetRevision() == revision && strings.Get("score") == "分數\n\"得分\"",
              "Failed reload changed catalog");
    }
    std::ofstream(path) << R"({"score":"old","score":"new"})";
    strings.Load(path, "zh");
    Check(strings.GetRevision() == revision + 1 && strings.Get("score") == "new", "Catalog reload");
}

void ParticleFile(const std::filesystem::path& path) {
    // Deliberately use a different field order from the writer.
    const std::string source = R"({
        "data": {
            "gravity": [-2, 40.5], "drag": 0.125,
            "size": {"end": 1, "start": 8},
            "shape": {"angle": 180, "type": "circle"},
            "color": {"start": [3,0,1,1], "end": [0,1,0,0]},
            "velocity": {"min": 5, "max": 15},
            "emission": {"loop": true, "duration": 2.5, "count": 50}
        },
        "name": "煙火", "type": "particle2d", "version": 1
    })";
    std::ofstream(path) << source;
    Check(std::holds_alternative<ParticleDefinition2D>(LoadSlopFile(path)),
          "Dispatch particle asset");
    auto p = LoadParticle2D(path);
    Check(p.Name == "煙火" && p.Count == 50 && p.Gravity.y == 40.5f, "Read particle");
    p.Name += " \"A\"\n";
    p.Count = 75;
    SaveParticle2D(path, p);
    const auto loaded = LoadParticle2D(path);
    Check(loaded.Name == p.Name && loaded.Count == 75 && loaded.Loop && loaded.Duration == 2.5f &&
              loaded.Angle == 180 && loaded.MinVelocity == 5 && loaded.MaxVelocity == 15 &&
              loaded.Gravity == glm::vec2(-2, 40.5f) && loaded.Drag == 0.125f &&
              loaded.StartSize == 8 && loaded.EndSize == 1 &&
              loaded.StartColor == glm::vec4(3, 0, 1, 1) &&
              loaded.EndColor == glm::vec4(0, 1, 0, 0),
          "Particle round trip");
    ParticleSystem2D particles;
    Canvas2D canvas({800, 600});
    canvas.Begin({800, 600});
    particles.Emit(loaded, {400, 300}, 0);
    particles.Draw(canvas, 1.25f);
    const auto& items = canvas.GetScene().SpriteItems;
    Check(items.size() == 75 && items.front().Size == glm::vec2(4.5f) &&
              items.front().Color == glm::vec4(1.5f, 0.5f, 0.5f, 0.5f),
          "Playback uses the loaded definition");
    canvas.Begin({800, 600});
    particles.Draw(canvas, loaded.Duration);
    Check(items.empty(), "One burst finishes even for a looping asset");

    p.Duration = 0;
    ExpectFailure<std::runtime_error>([&] { SaveParticle2D(path, p); });
    Check(LoadParticle2D(path).Duration == 2.5f, "Invalid save overwrote file");
    const auto reject = [&](const std::string& key, const std::string& replacement) {
        auto invalid = source;
        invalid.replace(invalid.find(key), key.size(), replacement);
        std::ofstream(path) << invalid;
        ExpectFailure<std::runtime_error>([&] { (void)LoadParticle2D(path); });
    };
    reject("particle2d", "scene");
    reject("version", "unknown");
    reject("\"version\": 1", "\"version\": 2");
    reject("circle", "box");
    reject("[-2, 40.5]", "[0]");
    reject("[-2, 40.5]", "[0, 1, 2]");
    reject("true", "1");
    reject("2.5", "-1");
    reject("40.5", "invalid");
}

void ParticleLinks(const std::filesystem::path& dir) {
    const auto asset = dir / "sparks.slop";
    const auto file = dir / "linked.slop";
    SceneDefinition scene{"Linked", {{"fx", "Burst", "", {}}}};
    auto& emitter = scene.Entities.front().Emitter.emplace();
    emitter.AssetPath = asset;
    emitter.Particle.Count = 27;
    SaveParticle2D(asset, emitter.Particle);
    SaveScene(file, scene);
    auto loaded = std::get<SceneDefinition>(LoadSlopFile(file));
    auto& link = loaded.Entities.front().Emitter.value();
    Check(link.AssetPath == asset && link.Particle.Count == 27 && link.LoadError.empty(),
          "Resolve linked particle");
    std::filesystem::create_directory(dir / "sub");
    const auto copy = dir / "sub" / "copy.slop";
    SaveScene(copy, loaded);
    emitter.Particle.Count = 43;
    SaveParticle2D(asset, emitter.Particle);
    auto reopened = std::get<SceneDefinition>(LoadSlopFile(copy));
    Check(reopened.Entities.front().Emitter->Particle.Count == 43,
          "Save As keeps particle reference");
    ExpectFailure<std::runtime_error>([&] { SaveScene(asset, loaded); });
    std::filesystem::remove(asset);
    ReloadParticleAsset(link);
    Check(!link.LoadError.empty() && link.Particle.Count == 0,
          "Missing asset is silent and repairable");
    SaveParticle2D(asset, emitter.Particle);
    ReloadParticleAsset(link);
    Check(link.LoadError.empty() && link.Particle.Count == 43, "Reload repaired link");
    std::filesystem::copy_file(file, asset, std::filesystem::copy_options::overwrite_existing);
    ReloadParticleAsset(link);
    Check(!link.LoadError.empty(), "Reject scene as particle without following recursive link");
    std::filesystem::remove(asset);
    std::filesystem::remove(file);
    std::filesystem::remove(copy);
    std::filesystem::remove(dir / "sub");
}

void ReflectedScene(const std::filesystem::path& path) {
    flecs::world world;
    world.import<TransformModule>();
    RegisterSceneComponents(world);
    RegisterSceneComponents(world);
    auto entity = world.entity();
    for (const auto& type : ComponentRegistry())
        type.Write(entity, {});
    Check(entity.get<PointLight>().Intensity == 1.f, "Registered components retain C++ defaults");
    Check(ecs_struct_get_member(world, world.id<PointLight>(), "Color")->type ==
              world.id<glm::vec3>(),
          "Flecs reflection");
    ApplySceneComponents(entity, {{"Model3D", {{"Path", std::string("models/crate.glb")}}},
                                  {"Camera3D", {{"VerticalFov", 40.f}}},
                                  {"RigidBody3D", {{"Type", std::string("KINEMATIC")}}},
                                  {"PhysicsMaterial3D", {{"Friction", .05f}, {"Restitution", .8f}}},
                                  {"CapsuleCollider3D",
                                   {{"Radius", .3f}, {"CylinderHeight", 1.4f},
                                    {"Offset", glm::vec3(0, 1, 0)}, {"IsTrigger", true},
                                    {"Filter", CollisionFilter3D{4, 2}}}},
                                  {"SphereCollider3D",
                                   {{"Radius", .27f},
                                    {"Filter", CollisionFilter3D{1ULL << 63, 3}}}}});
    entity.get_mut<Button>().Clicked = true;
    entity.get_mut<Control>().Position = {45, 75};
    ApplySceneComponents(
        entity, {{"PointLight", {{"Intensity", 3.5f}, {"Color", glm::vec3(.2f, .4f, .6f)}}},
                 {"Button", {{"Disabled", true}}},
                 {"Dropdown", {{"OpenAbove", true}, {"RowHeight", 16.f}}},
                 {"Slider", {{"Max", 100.f}, {"Value", 65.f}, {"WheelStep", 5.f}}},
                 {"ButtonMotion", {{"HoverY", .1f}, {"PressedSpeed", 2.f}}},
                 {"ButtonStyle", {{"UseHoverTextColor", true}, {"HoverTextColor", glm::vec4(.8f)},
                                  {"HoverColor", glm::vec4(.43f)},
                                  {"PressedBorderColor", glm::vec4(.4f)}}},
                 {"Rectangle2D", {{"Size", glm::vec2(4, 2)}, {"CornerRadius", .5f},
                                  {"BorderWidth", .125f}, {"BorderColor", glm::vec4(.25f)}}},
                 {"Circle2D", {{"Radius", 1.5f}, {"Thickness", .25f}, {"Color", glm::vec4(.2f)}}},
                 {"Line2D", {{"From", glm::vec2(-2, 0)}, {"To", glm::vec2(3, 4)},
                             {"Thickness", .125f}, {"Color", glm::vec4(.5f)}}},
                 {"Text2D", {{"Text", std::string("訓練")}, {"Key", std::string("TRAIN")},
                             {"FontPath", std::string("fonts/ui.ttf")}, {"Size", .35f},
                             {"Offset", glm::vec2(1, 2)}, {"Centered", false}, {"WrapWidth", 4.65f}}},
                 {"StackLayout", {{"Direction", std::string("HORIZONTAL")}, {"Spacing", 7.f}}},
                 {"Control", {{"OffsetMin", glm::vec2(5, 6)}, {"MarginBefore", 3.f}}},
                 {"UIImage", {{"Color", glm::vec4(1, .5f, .2f, 1)}}}});
    SceneDefinition scene{"Registry", {{"one", "Entity", "", {}}}};
    auto& components = scene.Entities.front().Components;
    entity.get_mut<ButtonMotion>().CurrentY = .04f;
    entity.get_mut<Dropdown>().Options = {"One", "Two"};
    entity.get_mut<Dropdown>().SetOpen(true);
    entity.get_mut<Slider>().Dragging = true;
    components = CaptureSceneComponents(entity);
    Check(!components.at("ButtonMotion").contains("CurrentY"), "Exclude animated button offset");
    Check(components.size() == ComponentRegistry().size() &&
              !components.at("Dropdown").contains("Options") &&
              !components.at("Slider").contains("Dragging") &&
              !components.at("Button").contains("Clicked") &&
              !components.at("Control").contains("Position"),
          "Exclude transient ECS fields");
    SaveScene(path, scene);
    auto loaded = std::get<SceneDefinition>(LoadSlopFile(path));
    flecs::world second;
    second.import<TransformModule>();
    RegisterSceneComponents(second);
    auto restored = second.entity();
    ApplySceneComponents(restored, loaded.Entities.front().Components);
    Check(CaptureSceneComponents(restored) == components && restored.get<Button>().Disabled &&
              restored.get<Text2D>().WrapWidth == 4.65f &&
              restored.get<Dropdown>().OpenAbove && restored.get<Dropdown>().RowHeight == 16 &&
              !restored.get<Dropdown>().Open && restored.get<Dropdown>().Options.empty() &&
              restored.get<Slider>().Value == 65 && restored.get<Slider>().WheelStep == 5 &&
              !restored.get<Slider>().Dragging &&
              restored.get<ButtonMotion>().HoverY == .1f &&
              restored.get<ButtonMotion>().CurrentY == 0 &&
              restored.get<ButtonStyle>().UseHoverTextColor &&
              restored.get<ButtonStyle>().HoverTextColor == glm::vec4(.8f) &&
              restored.get<ButtonStyle>().HoverColor == glm::vec4(.43f) &&
              restored.get<ButtonStyle>().PressedBorderColor == glm::vec4(.4f) &&
              restored.get<Rectangle2D>().BorderWidth == .125f &&
              restored.get<Rectangle2D>().CornerRadius == .5f &&
              restored.get<Circle2D>().Radius == 1.5f &&
              restored.get<Circle2D>().Thickness == .25f &&
              restored.get<Line2D>().Thickness == .125f &&
              !restored.get<Button>().Clicked && restored.get<PointLight>().Intensity == 3.5f &&
              restored.get<PointLight>().Color == glm::vec3(.2f, .4f, .6f) &&
              restored.get<StackLayout>().Direction == LayoutDirection::HORIZONTAL &&
              restored.get<StackLayout>().Spacing == 7 &&
              restored.get<Control>().MarginBefore == 3 &&
              restored.get<Control>().OffsetMin == glm::vec2(5, 6) &&
              restored.get<UIImage>().Color == glm::vec4(1, .5f, .2f, 1),
          "Registry round trip across worlds");
    ExpectFailure<std::runtime_error>([&] {
        ApplySceneComponents(restored, {{"StackLayout", {{"Direction", std::string("SIDEWAYS")}}}});
    });
    restored.remove<PointLight>();
    Check(!CaptureSceneComponents(restored).contains("PointLight"), "Removed reflected component");
    components["PointLight"]["Intensity"] = true;
    ExpectFailure<std::runtime_error>([&] { SaveScene(path, scene); });
    const auto read = [&](const char* json) {
        std::ofstream(path)
            << R"({"version":1,"type":"scene","name":"Test","data":{"entities":[{"id":"one","name":"A","components":)"
            << json << "}]}}";
        return std::get<SceneDefinition>(LoadSlopFile(path));
    };
    for (auto json : {R"({"Button":{"Disabled":1}})", R"({"PointLight":{"Color":[1,2]}})",
                      R"({"PointLight":{"Unknown":4}})", R"({"Button":{},"Button":{}})",
                      R"({"PointLight":{"Intensity":2,"Intensity":3}})"})
        ExpectFailure<std::runtime_error>([&] { (void)read(json); });
    auto partial = read(R"({"PointLight":{"Intensity":7}})");
    ApplySceneComponents(restored, partial.Entities.front().Components);
    Check(restored.get<PointLight>().Color == glm::vec3(1) &&
              restored.get<PointLight>().Intensity == 7,
          "Missing fields retain defaults");
}

void GameComponents(const std::filesystem::path& path) {
    using namespace sample_game;
    auto setup = [](flecs::world& world) {
        world.import<TransformModule>();
        RegisterSceneComponents(world);
        world.component<Knight>().add<SceneData>();
        world.component<Stats>().member(&Stats::HitPoints, "HitPoints").add<SceneData>();
        world.component<Runtime>();
        return ReflectSceneComponents(world);
    };

    flecs::world first;
    auto types = setup(first);
    auto knight = first.entity().add<Knight>().set<Stats>({23, 42}).add<Runtime>();
    SceneDefinition scene{"Game", {{"knight", "Knight", "", {}}}};
    scene.Entities.front().Components = CaptureSceneComponents(knight, types);
    SaveScene(path, scene, types);
    ExpectFailure<std::runtime_error>([&] { (void)LoadSlopFile(path); });

    flecs::world second;
    auto other = setup(second);
    auto loaded = std::get<SceneDefinition>(LoadSlopFile(path, nullptr, &other));
    auto copy = second.entity();
    ApplySceneComponents(copy, loaded.Entities.front().Components, other);
    Check(copy.has<Knight>() && !copy.has<Runtime>() && copy.get<Stats>().HitPoints == 23 &&
              copy.get<Stats>().IncomingDamage == 0, "Persist only opted-in fields and tags");
    copy.remove<Knight>();
    Check(!CaptureSceneComponents(copy, other).contains("sample_game::Knight"), "Remove game tag");

    auto read = [&](const char* fields) {
        std::ofstream(path)
            << R"({"version":1,"type":"scene","name":"Test","data":{"entities":[{"id":"one","name":"A","components":)"
            << fields << "}]}}";
        return std::get<SceneDefinition>(LoadSlopFile(path, nullptr, &other));
    };
    for (auto invalid : {R"({"sample_game::Stats":{"HitPoints":1.5}})",
                         R"({"sample_game::Stats":{"HitPoints":2147483648}})",
                         R"({"sample_game::Knight":{"Value":1}})",
                         R"({"sample_game::Runtime":{}})"})
        ExpectFailure<std::runtime_error>([&] { (void)read(invalid); });
    auto partial = read(R"({"sample_game::Stats":{}})");
    auto fresh = second.entity();
    ApplySceneComponents(fresh, partial.Entities.front().Components, other);
    Check(fresh.get<Stats>().HitPoints == 16, "Use game defaults for omitted fields");
}

void PrefabFile(const std::filesystem::path& path) {
    using namespace sample_game;
    flecs::world world;
    world.component<Stats>().member(&Stats::HitPoints, "HitPoints").add<SceneData>();
    world.component<Knight>().add<SceneData>();
    RegisterPrefabComponents(world);
    auto types = ReflectSceneComponents(world);
    auto prefab = world.prefab("Unit").set<PrefabSource>({"Unit", "unit.slop"}).add<Knight>();
    auto defaults = CapturePrefabNodes(prefab, types);
    Check(CapturePrefabOverrides(defaults, types).Components.empty(), "No default overrides");
    std::ofstream(path) << R"({"version":1,"type":"prefab","name":"Unit","components":)"
                           R"({"sample_game::Stats":{},"sample_game::Knight":null}})";
    LoadPrefabOverrides(prefab, path.parent_path(), types);
    Check(!prefab.has<Knight>() && prefab.get<Stats>().HitPoints == 16,
          "Add using defaults and remove tag");
    prefab.get_mut<Stats>().HitPoints = 24;
    auto changes = CapturePrefabOverrides(defaults, types);
    Check(!changes.Components.at("sample_game::Knight"), "Remember tag removal");
    SavePrefabOverrides(path, changes);
    prefab.add<Knight>().remove<Stats>();
    LoadPrefabOverrides(prefab, path.parent_path(), types);
    Check(!prefab.has<Knight>() && prefab.get<Stats>().HitPoints == 24, "Saved overrides");
    prefab.add<Knight>().remove<Stats>();
    SavePrefabOverrides(path, CapturePrefabOverrides(defaults, types));
    Check(std::get<PrefabOverrides>(LoadSlopFile(path, nullptr, &types)).Components.empty(),
          "Reset drops obsolete changes");
    std::filesystem::remove(path);
    LoadPrefabOverrides(prefab, path.parent_path(), types);
    Check(prefab.has<Knight>() && !prefab.has<Stats>(), "Missing file retains C++ prefab");

    prefab.set<Sprite2D>({"pieces/knight.png", {26, 26}})
        .set<SpriteEffect2D>({"animations/land.slop", "particles/dust.slop"});
    defaults = CapturePrefabNodes(prefab, types);
    prefab.get_mut<Sprite2D>().TexturePath = "pieces/騎士.png";
    prefab.get_mut<SpriteEffect2D>().ParticlePath.clear();
    prefab.get_mut<SpriteEffect2D>().Loop = true;
    changes = CapturePrefabOverrides(defaults, types);
    Check(changes.Components.at("Sprite2D")->size() == 1, "Keep default size and tint implicit");
    SavePrefabOverrides(path, changes);
    ApplySceneComponents(prefab, defaults.front().Defaults, types);
    LoadPrefabOverrides(prefab, path.parent_path(), types);
    Check(prefab.get<SpriteEffect2D>().Loop, "Round-trip animation loop override");
    Check(prefab.get<Sprite2D>().TexturePath == "pieces/騎士.png" &&
              prefab.get<SpriteEffect2D>().ParticlePath.empty() &&
              prefab.get<SpriteEffect2D>().AnimationPath == "animations/land.slop",
          "Round-trip texture and optional effect overrides");

    auto body = world.prefab().child_of(prefab).set_name("Body");
    body.set<Sprite2D>({"body.png", {12, 12}});
    auto effects = world.prefab().child_of(body).set_name("Effects");
    effects.set<SpriteEffect2D>({"land.slop", "dust.slop"});
    auto sibling = world.prefab().child_of(prefab).set_name("Shadow");
    sibling.set<Sprite2D>({"shadow.png", {12, 3}});
    defaults = CapturePrefabNodes(prefab, types);
    Check(defaults.size() == 4, "Discover all descendants");
    body.get_mut<Sprite2D>().Size.x = 42;
    effects.get_mut<SpriteEffect2D>().ParticlePath.clear();
    changes = CapturePrefabOverrides(defaults, types);
    Check(changes.Components.empty() && changes.Children.size() == 2 &&
              changes.Children.at("Body").at("Sprite2D")->size() == 1 &&
              changes.Children.contains("Body/Effects"),
          "Only changed descendants and fields");
    SavePrefabOverrides(path, changes);
    for (const auto& node : defaults)
        ApplySceneComponents(node.Entity, node.Defaults, types);
    Check(CapturePrefabOverrides(defaults, types).Children.empty(), "Restored child defaults");
    LoadPrefabOverrides(prefab, path.parent_path(), types);
    Check(body.get<Sprite2D>().Size.x == 42 && sibling.get<Sprite2D>().Size.x == 12 &&
              effects.get<SpriteEffect2D>().ParticlePath.empty(),
          "Independent child overrides");
    changes.Children["Missing"] = {};
    ExpectFailure<std::runtime_error>([&] { ApplyPrefabOverrides(prefab, changes, types); });
    changes.Children.clear();
    changes.Children["Body"]["Sprite2D"] = std::nullopt;
    ExpectFailure<std::runtime_error>([&] { ApplyPrefabOverrides(prefab, changes, types); });
    std::filesystem::remove(path);
}

void SceneInstances(const std::filesystem::path& path) {
    using namespace sample_game;
    flecs::world world;
    RegisterPrefabComponents(world);
    world.component<Stats>().member(&Stats::HitPoints, "HitPoints").add<SceneData>();
    world.component<PrefabSource>().add(flecs::OnInstantiate, flecs::DontInherit);
    auto types = ReflectSceneComponents(world);
    auto prefab =
        world.prefab("Knight").set<PrefabSource>({"Knight", "knight.slop"}).set<Stats>({23});
    auto body = world.prefab().child_of(prefab).set_name("Body");
    body.set<Sprite2D>({"knight.png", {26, 26}});
    world.prefab().child_of(body).set_name("Effects").set<SpriteEffect2D>(
        {"land.slop", "dust.slop"});
    auto one = InstantiatePrefab(prefab, {"Knight", {}}, types);
    auto two = InstantiatePrefab(prefab, {"Knight", {}}, types);
    Check(one.size() == 3 && one.front().Entity.has(flecs::IsA, prefab), "Flecs prefab hierarchy");
    one.front().Entity.get_mut<Stats>().HitPoints = 11;
    one.back().Entity.get_mut<SpriteEffect2D>().ParticlePath.clear();
    Check(two.front().Entity.get<Stats>().HitPoints == 23 &&
              two.back().Entity.get<SpriteEffect2D>().ParticlePath == "dust.slop",
          "Independent instances");
    SceneDefinition scene{"Board", {{"a", "Knight A", "", {}}, {"b", "Knight B", "a", {}}}};
    scene.Entities[0].Prefab = CapturePrefabOverrides(one, types);
    scene.Entities[1].Prefab = CapturePrefabOverrides(two, types);
    scene.Entities[1].Local.Position.x = 3;
    SaveScene(path, scene, types);
    const auto loaded = std::get<SceneDefinition>(LoadSlopFile(path, nullptr, &types));
    auto& a = *loaded.Entities[0].Prefab;
    auto& b = *loaded.Entities[1].Prefab;
    Check(a.Name == "Knight" && a.Components.size() == 1 && a.Children.size() == 1 &&
              b.Components.empty() && b.Children.empty() && loaded.Entities[1].Parent == "a" &&
              loaded.Entities[1].Local.Position.x == 3,
          "Keep only per-instance differences");
    prefab.get_mut<Stats>().HitPoints = 30;
    auto first = InstantiatePrefab(prefab, a, types);
    auto second = InstantiatePrefab(prefab, b, types);
    Check(first.front().Entity.get<Stats>().HitPoints == 11 &&
              first.back().Entity.get<SpriteEffect2D>().ParticlePath.empty() &&
              second.front().Entity.get<Stats>().HitPoints == 30,
          "New defaults preserve instance overrides");
    ExpectFailure<std::runtime_error>([&] { InstantiatePrefab(prefab, {"Missing", {}}, types); });

    auto definition = loaded;
    const auto asset = path.parent_path() / "knight.slop";
    PrefabOverrides overrides{"Knight", {}};
    overrides.Components["sample_game::Stats"] = SceneFields{{"HitPoints", 42}};
    SavePrefabOverrides(asset, overrides);
    auto instance = definition.Instantiate(world, {{"Knight", overrides}});
    auto left = instance.Find("a");
    auto right = instance.Find("b");
    Check(left.get<Stats>().HitPoints == 11 && right.get<Stats>().HitPoints == 42 &&
              prefab.get<Stats>().HitPoints == 30 && right.parent() == left,
          "Scene resolves C++ defaults, prefab asset, then instance fields");
    Check(CapturePrefabOverrides(instance.Prefabs.at(right.id()), types).Components.empty(),
          "Saved asset defaults are not scene overrides");
    Check(left.lookup("Body").lookup("Effects").get<SpriteEffect2D>().ParticlePath.empty(),
          "Scene keeps nested prefab overrides");
    LoadPrefabOverrides(prefab, path.parent_path(), types);
    std::filesystem::remove(asset);
    auto next = definition.Instantiate(world);
    Check(next.Find("b").get<Stats>().HitPoints == 42 && next.Find("a").get<Stats>().HitPoints == 11,
          "Runtime instances use preloaded prefab defaults and local overrides without files");
    prefab.get_mut<Stats>().HitPoints = 30;
    Check(definition.Instantiate(world).Find("b").get<Stats>().HitPoints == 30 &&
              right.get<Stats>().HitPoints == 42,
          "New instance uses current defaults without changing existing entities");
    const int before = world.count<SceneIdentity>();
    definition.Entities.back().Prefab->Children["Invalid"] = {};
    ExpectFailure<std::runtime_error>([&] { definition.Instantiate(world); });
    Check(world.count<SceneIdentity>() == before && right.is_alive(),
          "Rollback partial scene on invalid child path");
    definition.Entities.back().Prefab->Name = "Missing";
    ExpectFailure<std::runtime_error>([&] { definition.Instantiate(world); });
    Check(world.count<SceneIdentity>() == before && left.is_alive(),
          "Rollback partial scene on missing prefab");
    std::filesystem::remove(path);
}

void SceneFile(const std::filesystem::path& path) {
    SceneDefinition scene{"Test scene", {{"child", "Child", "root", {}}, {"root", "Root", "", {}}}};
    auto& effect = scene.Entities[0].Emitter.emplace().Particle;
    effect.Count = 83;
    effect.Gravity = {-18, 42};
    auto& sprite = scene.Entities[0].Sprite.emplace();
    sprite.TexturePath = "images/ground.png";
    sprite.Size = {4, 2};
    sprite.Color = {1, .5f, .3f, 1};
    scene.Entities[1].Camera = Camera2D{{12, 8}};
    scene.Entities[1].Visible = false;
    auto& local = scene.Entities[0].Local;
    local.Position = {1, 2, 3};
    local.Scale = {2, 1, 1};
    local.Rotation = glm::quat{0, 0, 1, 0};
    SaveScene(path, scene);
    auto result = std::get<SceneDefinition>(LoadSlopFile(path));
    Check(result.Name == scene.Name && result.Entities.size() == 2, "Scene dispatch");
    flecs::world world;
    result.Entities[0].Components["Button"] = SceneFields{{"Disabled", true}};
    auto instance = result.Instantiate(world);
    auto entity = instance.Find("child");
    Check(!IsSceneVisible(entity) && entity.get<SceneIdentity>().Visible,
          "A hidden scene parent hides its children without changing their visibility");
    entity.parent().get_mut<SceneIdentity>().Visible = true;
    Check(IsSceneVisible(entity), "Showing the parent restores its children");
    Check(entity.parent() == instance.Find("root") && !instance.Find("unknown") &&
              entity.get<SceneIdentity>().Name == "Child" && entity.get<Button>().Disabled &&
              entity.get<Transform>().Position == local.Position &&
              entity.get<Sprite2D>().TexturePath == sprite.TexturePath &&
              entity.get<ParticleEmitter2D>().Particle.Count == 83 &&
              entity.parent().has<Camera2D>(),
          "Scene resolves later parents and built-in components");
    result.Entities.back().Parent = "child";
    ExpectFailure<std::runtime_error>([&] { result.Instantiate(world); });
    Check(world.count<SceneIdentity>() == 2, "Cyclic instance does not leak entities");
    const auto& child = result.Entities.front();
    Check(child.Parent == "root" && child.Id == "child" && child.Name == "Child" &&
              child.Local.Position == local.Position && child.Local.Scale == local.Scale &&
              child.Local.Rotation == local.Rotation,
          "Scene child transform round trip");
    ExpectFailure<std::runtime_error>([&] { (void)LoadParticle2D(path); });
    Check(child.Emitter && child.Emitter->Particle.Count == effect.Count &&
              child.Emitter->Particle.Gravity == effect.Gravity && child.Emitter->Particle.Loop &&
              !result.Entities.back().Emitter,
          "Optional emitter round trip");
    Check(child.Sprite && child.Sprite->Size == sprite.Size &&
              child.Sprite->Color == sprite.Color &&
              child.Sprite->TexturePath == sprite.TexturePath && !child.Camera &&
              result.Entities.back().Camera &&
              result.Entities.back().Camera->Size == glm::vec2(12, 8),
          "Sprite and camera round trip");
    scene.Entities[0].Camera.emplace();
    ExpectFailure<std::runtime_error>([&] { SaveScene(path, scene); });
    scene.Entities[0].Camera.reset();
    sprite.Size.x = 0;
    ExpectFailure<std::runtime_error>([&] { SaveScene(path, scene); });
    sprite.Size.x = 4;
    effect.Duration = 0;
    ExpectFailure<std::runtime_error>([&] { SaveScene(path, scene); });
    scene.Entities[0].Emitter.reset();
    SaveScene(path, scene);
    Check(!std::get<SceneDefinition>(LoadSlopFile(path)).Entities.front().Emitter,
          "Emitter removal persists");
    scene.Entities[1].Parent = "child";
    ExpectFailure<std::runtime_error>([&] { SaveScene(path, scene); });
    scene.Entities[1].Parent = "unknown";
    ExpectFailure<std::runtime_error>([&] { SaveScene(path, scene); });
    scene.Entities[1].Id = "child";
    ExpectFailure<std::runtime_error>([&] { SaveScene(path, scene); });
    std::ofstream(path)
        << R"({"version":1,"type":"scene","name":"Test","data":{"entities":[{"id":"root","name":"root","components":{"Unknown":{}}}]}})";
    ExpectFailure<std::runtime_error>([&] { (void)LoadSlopFile(path); });
    std::ofstream(path) << R"({"version":1,"type":"unknown","name":"Test","data":{}})";
    ExpectFailure<std::runtime_error>([&] { (void)LoadSlopFile(path); });
}
} // namespace

int main() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir =
        std::filesystem::temp_directory_path() / ("slop_serialization_" + std::to_string(stamp));
    std::filesystem::create_directory(dir);
    auto project = dir / "game.slop";
    std::ofstream(project) << R"({"version":1,"type":"project","name":"Game",)"
                              R"("data":{"module":"build/components","assets":"assets"}})";
    ExpectFailure<std::runtime_error>([&] { (void)LoadProject(project); });
    std::filesystem::create_directory(dir / "assets");
    auto definition = LoadProject(project);
    Check(definition.Name == "Game" && definition.Module == dir / "build/components" &&
              definition.Assets == dir / "assets",
          "Resolve project paths relative to the manifest without loading native code");
    Check(definition.Window.Title == "Game" && definition.Window.Width == 1280 &&
              definition.Window.Height == 720 && definition.Window.Resizable,
          "Old manifests inherit the project name and default window");
    auto write_window = [&](const char* json) {
        std::ofstream(project) << R"({"version":1,"type":"project","name":"Game",)"
                                  R"("data":{"window":)" << json
                               << R"(,"module":"components","assets":"assets"}})";
    };
    write_window(R"({"width":1284,"title":"King Hunt","height":1020,"resizable":false})");
    auto window = LoadProject(project).Window;
    Check(window.Title == "King Hunt" && window.Width == 1284 && window.Height == 1020 &&
              !window.Resizable, "Read game window settings independent of field order");
    for (auto invalid : {"false", R"({"width":0})", R"({"height":-1})", R"({"width":2147483648})",
                         R"({"resizable":1})"}) {
        write_window(invalid);
        ExpectFailure<std::runtime_error>([&] { (void)LoadProject(project); });
    }
    const auto cue = dir / "invalid_cue.slop";
    for (auto field : {"bus: unknown", "pitch: 0", "pitch: [2, 1]", "pitch: [1]",
                       "pitch: .nan", "volume: -1"}) {
        std::ofstream(cue) << "version: 1\ntype: audio_cue\nclip: sounds/hit\n" << field;
        ExpectFailure<std::runtime_error>([&] { (void)LoadSlopFile(cue); });
    }
    std::filesystem::remove(cue);
    Check(definition.Scenes.empty() && !definition.StartupScene, "Scenes are optional");
    auto write_scenes = [&](const char* fields) {
        std::ofstream(project) << R"({"version":1,"type":"project","name":"Game","data":{)"
                               << fields << R"(,"module":"components","assets":"assets"}})";
    };
    for (auto folder : {"ui", "world"}) {
        const auto directory = dir / "assets" / folder;
        std::filesystem::create_directory(directory);
        SaveScene(directory / "shop.slop", {"Shop", {}});
    }
    write_scenes(R"("startup_scene":"ui/shop")");
    auto game = LoadProject(project);
    Check(game.StartupScene == "ui/shop" && game.Scenes.at("ui/shop") == "ui/shop.slop" &&
              game.Scenes.at("world/shop") == "world/shop.slop" && !game.Scenes.contains("shop"),
          "Same filenames in different folders have distinct asset paths");
    for (auto invalid : {R"("startup_scene":"shop")", R"("startup_scene":"../shop")",
                         R"("startup_scene":"/shop")", R"("startup_scene":"ui/shop.slop")"}) {
        write_scenes(invalid);
        ExpectFailure<std::runtime_error>([&] { (void)LoadProject(project); });
    }
    std::ofstream(dir / "assets/ui/icon.png");
    std::ofstream(dir / "assets/ui/icon.jpg");
    ExpectFailure<std::runtime_error>([&] { game.IndexAssets(); });
    std::filesystem::remove_all(dir / "assets");
    std::ofstream(project) << R"({"version":1,"type":"project","name":"Game",)"
                              R"("data":{"module":"../components","assets":"assets"}})";
    ExpectFailure<std::runtime_error>([&] { (void)LoadSlopFile(project); });
    std::filesystem::remove(project);
    Translations(dir / "strings.json");
    AnimationFile(dir / "animation.slop");
    CustomEvents(dir / "animation.slop");
    std::filesystem::remove(dir / "animation.slop");
    ParticleFile(dir / "firework.slop");
    YamlScene(dir / "scene.slop");
    SceneFile(dir / "scene.slop");
    ExpectFailure<std::runtime_error>([&] { (void)LoadProject(dir / "scene.slop"); });
    ParticleLinks(dir);
    ReflectedScene(dir / "scene.slop");
    GameComponents(dir / "scene.slop");
    PrefabFile(dir / "unit.slop");
    SceneInstances(dir / "instances.slop");
    std::filesystem::remove(dir / "scene.slop");
    std::filesystem::remove(dir / "strings.json");
    std::filesystem::remove(dir / "firework.slop");
    std::filesystem::remove(dir);
}
