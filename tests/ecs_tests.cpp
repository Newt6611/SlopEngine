#include "engine/assets/sprite_animation_clip.h"
#include "engine/components/fly_camera_controller.h"
#include "engine/components/label.h"
#include "engine/components/localized_text.h"
#include "engine/components/sprite_animator.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/transform.h"
#include "engine/ecs/world.h"
#include "engine/input/input.h"
#include "engine/localization/localization.h"
#include "engine/modules/modules.h"
#include "engine/systems/sprite_animation_system.h"
#include "engine/systems/transform_system.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace {
using namespace slop;

// Keep checks active in Release builds.
#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr)) {                                                                             \
            std::fprintf(stderr, "%s:%d: %s failed: %s\n", __FILE__, __LINE__, __func__, #expr);   \
            std::exit(EXIT_FAILURE);                                                               \
        }                                                                                          \
    } while (false)

struct Health {
    int Value;
};

void ComponentsAndQueries() {
    World world;
    auto player = world.AddEntity();
    auto copy = player;
    player.AddComponent<Health>(10);
    player.AddComponent<Transform>();
    world.AddEntity().AddComponent<Health>(20);
    world.AddEntity().AddComponent<Transform>();

    int matches = 0;
    world.Each<Health, const Transform>([&](Health& health, const Transform&) {
        ++matches;
        health.Value -= 3;
    });
    CHECK(matches == 1);
    const World& read_only = world;
    read_only.Each<Health, Transform>([&](flecs::entity handle, auto& health, const Transform&) {
        static_assert(std::is_const_v<std::remove_reference_t<decltype(health)>>);
        CHECK(Entity(handle) == player);
        CHECK(health.Value == 7);
        ++matches;
    });
    CHECK(matches == 2);
    CHECK(copy.GetComponent<Health>().Value == 7);
    CHECK(player.RemoveComponent<Health>());
    CHECK(!player.HasComponent<Health>());
    CHECK(!player.RemoveComponent<Health>());
    CHECK(world.DestroyEntity(player));
    CHECK(world.AddEntity().IsValid());
    CHECK(!copy.IsValid());
    CHECK(!world.DestroyEntity(copy));
}

struct Selected {};

void TagsAndSceneEntities() {
    World world;
    auto root = world.AddEntity();
    auto child = root.AddChild();
    auto empty = world.AddEntity();
    root.AddComponent<Health>(1);
    child.AddComponent<Health>(2);
    child.AddComponent<Selected>();
    int count = 0;
    world.EachRoot([&](Entity e) {
        CHECK(e == root || e == empty);
        ++count;
    });
    CHECK(count == 2);
    CHECK(child.HasComponent<Selected>());
    CHECK(child.RemoveComponent<Selected>());
    CHECK(!child.HasComponent<Selected>());
    CHECK(child.GetParent() == root);
    CHECK(child.GetComponent<Health>().Value == 2);
}

void Hierarchy() {
    World world, other;
    auto root = world.AddEntity();
    auto a = root.AddChild();
    auto b = root.AddChild();
    auto leaf = a.AddChild();
    CHECK(!root.SetParent(leaf));
    CHECK(!a.SetParent(a));
    CHECK(!a.SetParent(other.AddEntity()));
    CHECK(!other.DestroyEntity(a));
    CHECK(a.SetParent(root));
    CHECK(root.GetChildren().size() == 2);
    CHECK(root.GetChildren()[0] == a);
    CHECK(a.SetParent(b));
    CHECK(a.GetParent() == b);
    CHECK(root.GetChildren().size() == 1);
    CHECK(a.SetParent(root));
    CHECK(b.GetChildren().empty());
    CHECK(root.GetChildren().size() == 2);
    CHECK(root.GetChildren()[0] == b && root.GetChildren()[1] == a);
    CHECK(world.DestroyEntity(root));
    CHECK(a.IsValid() && !a.GetParent());
    CHECK(b.IsValid() && !b.GetParent());
    CHECK(leaf.GetParent() == a);
}

void OrderedChildrenAndDeletion() {
    World world;
    auto root = world.AddEntity();
    auto first = root.AddChild();
    auto middle = root.AddChild();
    auto last = root.AddChild();
    auto child = middle.AddChild();
    auto leaf = child.AddChild();
    child.AddComponent<Transform>().Position.x = 3;
    first.AddComponent<Health>(1);
    last.AddComponent<Selected>();
    CHECK(first.RemoveComponent<Health>());
    CHECK(root.GetChildren().size() == 3);
    CHECK(root.GetChildren()[0] == first);
    CHECK(root.GetChildren()[1] == middle);
    CHECK(root.GetChildren()[2] == last);

    CHECK(world.DestroyEntity(middle));
    CHECK(!middle.GetParent() && middle.GetChildren().empty());
    CHECK(root.GetChildren().size() == 2);
    CHECK(root.GetChildren()[0] == first && root.GetChildren()[1] == last);
    CHECK(child.IsValid() && !child.GetParent());
    CHECK(child.GetComponent<Transform>().Position.x == 3);
    CHECK(leaf.GetParent() == child);
    CHECK(child.SetParent(root));
    CHECK(root.GetChildren().back() == child);
}

void CheckMatrix(const glm::mat4& actual, const glm::mat4& expected) {
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            CHECK(std::abs(actual[col][row] - expected[col][row]) < 1e-5f);
        }
    }
}

void TransformHierarchy() {
    World world;
    world.AddSystem<TransformSystem>();
    auto root = world.AddEntity();
    auto& base = root.AddComponent<Transform>();
    base.Position.x = 5;
    base.Scale = glm::vec3{2};
    base.Rotation = glm::angleAxis(0.5f, glm::vec3{0, 0, 1});
    const auto parent_matrix = base.GetMatrix();
    auto group = root.AddChild(); // No transform on this intermediate node.
    auto child = world.AddEntity();
    child.AddComponent<Transform>().Position.y = 3;
    const auto local = child.GetComponent<Transform>().GetMatrix();
    CHECK(child.SetParent(group, ParentMode::KEEP_LOCAL));
    world.Update(0);
    CheckMatrix(child.GetComponent<Transform>().GetMatrix(), local);
    CheckMatrix(child.GetComponent<Transform>().WorldMatrix, parent_matrix * local);

    // Reparenting must see edits made since the last update.
    root.GetComponent<Transform>().Position.x = 9;
    const auto expected = root.GetComponent<Transform>().GetMatrix() * local;
    auto target = world.AddEntity();
    target.AddComponent<Transform>().Position.z = 7;
    CHECK(child.SetParent(target, ParentMode::KEEP_WORLD));
    world.Update(0);
    CheckMatrix(child.GetComponent<Transform>().WorldMatrix, expected);
    CHECK(child.RemoveParent(ParentMode::KEEP_WORLD));
    CheckMatrix(child.GetComponent<Transform>().GetMatrix(), expected);
    target.GetComponent<Transform>().Scale.x = 0;
    CHECK(!child.SetParent(target, ParentMode::KEEP_WORLD));
    CHECK(!child.GetParent());
    CheckMatrix(child.GetComponent<Transform>().GetMatrix(), expected);
}

struct TraceSystem {
    using Phase = phase::Gameplay;
    std::string& Trace;
    char Id;

    void Update(World& world) {
        Trace += Id;
        if (Id == 'A' && world.GetTime().DeltaTime == 0.25f) {
            world.AddSystem<TraceSystem>(Trace, 'C');
        }
    }
};

void NativeSystems() {
    Sprite first, second;
    SpriteAnimationClip clip({{first, 0.25}, {second, 0.25}});
    SpriteAnimationLibrary library;
    library.AddClip("play", clip);
    Localization localization;
    std::string trace;
    World world;
    // Import in reverse execution order and check that repeated imports are idempotent.
    auto& rendering = world.Import<RenderModule>().Rendering;
    CHECK(&world.Import<RenderModule>().Rendering == &rendering);
    world.Import<AnimationModule>();
    world.Import<AnimationModule>();
    world.Import<LocalizationModule>(localization);
    world.Update(0);

    auto label = world.AddEntity();
    label.AddComponent<LocalizedText>("score");
    label.AddComponent<Label>();
    auto sprite = world.AddEntity();
    sprite.AddComponent<Transform>();
    sprite.AddComponent<SpriteRenderer>();
    auto& animator = sprite.AddComponent<SpriteAnimator>(library);
    animator.OnFrame("play", 1, [&] {
        CHECK(label.GetComponent<Label>().Text == "changed");
        CHECK(sprite.GetComponent<SpriteRenderer>().Sprite == &second);
        CHECK(sprite.RemoveComponent<SpriteAnimator>());
        sprite.GetComponent<Transform>().Position.x = 7;
        world.AddSystem<TraceSystem>(trace, 'D');
    });
    animator.OnComplete("play", [&] { trace += 'C'; });
    animator.Play("play");
    world.Update(0);
    CHECK(sprite.GetComponent<SpriteRenderer>().Sprite == &first);
    world.Update(0.125f);
    CHECK(sprite.GetComponent<SpriteRenderer>().Sprite == &first);
    label.GetComponent<LocalizedText>().SetKey("changed");
    world.Update(0.375f);
    CHECK(trace == "C");
    CHECK(!sprite.HasComponent<SpriteAnimator>());
    CHECK(rendering.GetScene().SpriteItems.size() == 1);
    CHECK(rendering.GetScene().SpriteItems.front().ModelToWorld[3].x == 7);
    CHECK(world.DestroyEntity(sprite));
    world.Update(0);
    CHECK(trace == "CD");
    CHECK(rendering.GetScene().SpriteItems.empty());
}

struct SpawnSystem {
    using Phase = phase::Gameplay;
    RenderSystem* Rendering = nullptr;
    void Update(World& world) {
        if (!Rendering) {
            auto sprite = world.AddEntity();
            sprite.AddComponent<Transform>().Position.x = 4;
            sprite.AddComponent<SpriteRenderer>();
            Rendering = &world.Import<RenderModule>().Rendering;
        }
    }
};

void LateModuleImport() {
    World world;
    auto& spawn = world.AddSystem<SpawnSystem>();
    world.Update(0);
    CHECK(spawn.Rendering != nullptr);
    CHECK(spawn.Rendering->GetScene().SpriteItems.empty());
    world.Update(0);
    const auto& items = spawn.Rendering->GetScene().SpriteItems;
    CHECK(items.size() == 1);
    CHECK(items.front().ModelToWorld[3].x == 4);
}

class CameraInput final : public Input {
public:
    bool Forward = false;
    bool Look = false;
    bool Preview = false;
    bool Reset = false;
    bool Captured = false;
    glm::vec2 Delta{};

    bool GetKeyDown(Key key) const override {
        return (key == Key::W && Forward) || (key == Key::L && Preview) || (key == Key::R && Reset);
    }
    bool GetKeyPressed(Key) const override { return false; }
    bool GetKeyReleased(Key) const override { return false; }
    bool GetMouseButtonDown(MouseButton button) const override {
        return Look && button == MouseButton::RIGHT;
    }
    bool GetMouseButtonPressed(MouseButton) const override { return false; }
    bool GetMouseButtonReleased(MouseButton) const override { return false; }
    glm::vec2 GetMousePosition() const override { return {}; }
    bool HasMouseFocus() const override { return true; }
    glm::vec2 GetMouseDelta() const override { return Delta; }
    bool IsMouseCaptured() const override { return Captured; }
    void SetMouseCapture(bool captured) override { Captured = captured; }
};

void CameraAndLights() {
    CameraInput input;
    World world;
    world.BindInput(input);
    const auto& scene = world.Import<RenderModule>().Rendering.GetScene();
    world.Import<CameraModule>();
    auto camera = world.AddEntity();
    camera.AddComponent<Transform>().Position.z = 3;
    camera.AddComponent<Camera>();
    camera.AddComponent<ActiveCamera>();
    camera.AddComponent<FlyCameraController>().EnableLightPreview = true;
    auto flashlight = camera.AddChild();
    flashlight.AddComponent<Transform>();
    flashlight.AddComponent<SpotLight>();
    auto point = camera.AddChild();
    point.AddComponent<Transform>().Position.x = 1;
    point.AddComponent<PointLight>();
    world.AddEntity().AddComponent<DirectionalLight>().SurfaceToLight = {0, 1, 0};

    input.Forward = input.Look = true;
    input.Delta = {750, 0};
    world.Update(0.25f);
    CHECK(world.GetTime().DeltaTime == 0.25f);
    CHECK(input.Captured);
    CHECK(scene.View && !scene.PreviewLight);
    CHECK(scene.Sun && scene.Sun->SurfaceToLight.y == 1);
    CHECK(scene.View->GetPosition().z == 2.25f);
    CHECK(scene.View->GetForward().z == -1);
    CHECK(scene.SpotLights.size() == 1);
    CHECK(scene.SpotLights.front().Position == scene.View->GetPosition());

    input.Forward = false;
    world.Update(0);
    CHECK(scene.View->GetForward().x > 0.99f);
    CHECK(glm::distance(scene.SpotLights.front().Forward, scene.View->GetForward()) < 1e-5f);
    CHECK(scene.PointLights.size() == 1);
    CHECK(std::abs(scene.PointLights.front().Position.z - 3.25f) < 1e-5f);

    input.Preview = input.Forward = true;
    world.Update(1);
    CHECK(scene.PreviewLight && !input.Captured);
    CHECK(scene.View->GetPosition().z == 2.25f);
    CHECK(scene.SpotLights.front().Forward.x > 0.99f);
    input.Preview = input.Look = false;
    input.Reset = true;
    world.Update(0);
    CHECK(!scene.PreviewLight && scene.View->GetPosition().z == 3);
    CHECK(scene.SpotLights.front().Forward.z == -1);

    CHECK(world.DestroyEntity(camera));
    world.Update(0);
    CHECK(!scene.View && !scene.PreviewLight);
    CHECK(scene.SpotLights.front().Position == glm::vec3(0));

    CHECK(world.DestroyEntity(point));
    auto fixed = world.AddEntity();
    fixed.AddComponent<PointLight>().Position.x = 9;
    world.Update(0);
    CHECK(scene.PointLights.size() == 1 && scene.PointLights.front().Position.x == 9);
}

void ActiveCameraSelection() {
    World world;
    const auto& scene = world.Import<RenderModule>().Rendering.GetScene();
    auto parent = world.AddEntity();
    parent.AddComponent<Transform>().Position.x = 7;
    auto first = parent.AddChild();
    first.AddComponent<Transform>().Position.x = 1;
    first.AddComponent<Camera>().SetOrthographic(10, 0.1f, 100);
    first.AddComponent<ActiveCamera>();
    auto second = world.AddEntity();
    second.AddComponent<Transform>().Position.x = 2;
    second.AddComponent<Camera>();
    world.Update(0);
    CHECK(scene.View && scene.View->GetPosition().x == 8);
    CHECK(scene.View->GetProjectionType() == ProjectionType::ORTHOGRAPHIC);
    second.AddComponent<ActiveCamera>();
    try {
        world.Update(0);
        CHECK(false);
    } catch (const log::FatalError&) {
        CHECK(first.RemoveComponent<ActiveCamera>());
    }
    world.Update(0);
    CHECK(scene.View && scene.View->GetPosition().x == 2);
    CHECK(scene.View->GetProjectionType() == ProjectionType::PERSPECTIVE);
}

void CallbackFailure() {
    Sprite frame;
    SpriteAnimationClip clip({{frame, 0.25}});
    SpriteAnimationLibrary library;
    library.AddClip("play", clip);
    World world;
    world.AddSystem<SpriteAnimationSystem>();
    world.Import<RenderModule>();
    auto sprite = world.AddEntity();
    sprite.AddComponent<SpriteRenderer>();
    auto& animator = sprite.AddComponent<SpriteAnimator>(library);
    try {
        world.Update(-1);
        CHECK(false);
    } catch (const log::FatalError&) {
        CHECK(sprite.IsValid());
    }
    animator.OnComplete("play", [] { throw std::runtime_error("animation failed"); });
    animator.Play("play");
    try {
        world.Update(0.25f);
        CHECK(false);
    } catch (const std::runtime_error& error) {
        CHECK(std::string(error.what()) == "animation failed");
    }
    world.Update(0);
}

struct NativeMovement {
    explicit NativeMovement(flecs::world& ecs) {
        ecs.system<Transform>().kind<phase::Gameplay>().each(
            [](Transform& transform) { transform.Position.x += 2; });
    }
};

void NativeGameplayModule() {
    World world;
    world.Import<TransformModule>();
    world.Import<NativeMovement>();
    auto player = world.AddEntity();
    player.AddComponent<Transform>();
    world.Update(0);
    CHECK(player.GetComponent<Transform>().WorldMatrix[3].x == 2);
}

void RecycledSystemIds() {
    std::string trace;
    World world;
    auto temporary = world.AddEntity();
    CHECK(world.DestroyEntity(temporary));
    world.AddSystem<TraceSystem>(trace, 'A');
    world.AddSystem<TraceSystem>(trace, 'B');
    world.Update(0.25f);
    CHECK(trace == "AB");
    trace.clear();
    world.Update(0.5f);
    CHECK(trace == "ABC");
}
} // namespace

int main() {
    ComponentsAndQueries();
    TagsAndSceneEntities();
    Hierarchy();
    OrderedChildrenAndDeletion();
    TransformHierarchy();
    RecycledSystemIds();
    NativeGameplayModule();
    NativeSystems();
    LateModuleImport();
    CameraAndLights();
    ActiveCameraSelection();
    CallbackFailure();
}
