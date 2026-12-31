#include "game_module.h"

#include "engine/assets/scene.h"
#include "engine/components/physics_material_3d.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/scene_3d.h"
#include "engine/components/sphere_collider_3d.h"
#include "engine/ecs/pipeline.h"
#include "engine/input/input.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace {
struct StartingPose {
    flecs::entity Entity;
    slop::Transform Pose;
};

struct Playground {
    flecs::entity Camera;
    flecs::entity Lift;
    float LiftHeight = 0;
    float Elapsed = 0;
    std::vector<StartingPose> Bodies;
    std::vector<flecs::entity> Balls;
};

void ThrowBall(flecs::world& world, Playground& game, const slop::Input& input) {
    const auto& viewport = world.get<slop::Viewport3D>();
    if (viewport.Size.x <= 0 || viewport.Size.y <= 0)
        return;
    const auto& pose = game.Camera.get<slop::Transform>();
    glm::vec2 ndc{0};
    if (!input.IsMouseCaptured() && input.HasMouseFocus())
        ndc = (input.GetMousePosition() / viewport.Size * 2.f - 1.f) * glm::vec2{1, -1};
    const auto ray = glm::inverse(viewport.Projection) * glm::vec4(ndc, 1, 1);
    const auto direction = pose.Rotation * glm::normalize(glm::vec3(ray));

    if (game.Balls.size() >= 32) {
        game.Balls.front().destruct();
        game.Balls.erase(game.Balls.begin());
    }
    constexpr float mass = 1.5f;
    constexpr float speed = 32.f;
    auto ball = world.entity()
                    .set<slop::Transform>(
                        {.Position = pose.Position + direction * .65f, .Scale = glm::vec3{.54f}})
                    .set<slop::RigidBody3D>(
                        {.Type = slop::BodyType::DYNAMIC, .Mass = mass, .Continuous = true})
                    .set<slop::PhysicsMaterial3D>({.Friction = .4f, .Restitution = .65f})
                    .add<slop::SphereCollider3D>()
                    .set<slop::Model3D>({"models/ball.glb"});
    ball.emit<slop::ApplyImpulse3D>({direction * (mass * speed)});
    game.Balls.push_back(ball);
}

void OnStart(flecs::world& world) {
    Playground game;
    world.each(
        [&](flecs::entity entity, const slop::SceneIdentity& id, const slop::Transform& pose) {
            if (entity.has<slop::ActiveCamera>())
                game.Camera = entity;
            if (id.Id == "lift") {
                game.Lift = entity;
                game.LiftHeight = pose.Position.y;
            }
            if (entity.has<slop::RigidBody3D>())
                game.Bodies.push_back({entity, pose});
        });
    world.set<Playground>(std::move(game));
}

void Update(flecs::world& world, float delta) {
    auto& game = world.get_mut<Playground>();
    const auto& input = world.get<slop::InputState>().Device;
    const bool reset = input.GetKeyPressed(slop::Key::R);
    if (reset) {
        game.Elapsed = 0;
        for (const auto& body : game.Bodies) {
            body.Entity.set<slop::Transform>(body.Pose);
            // Rebuild the Jolt body at the authored pose to discard velocity too.
            body.Entity.modified<slop::RigidBody3D>();
        }
    }
    std::erase_if(game.Balls, [reset](flecs::entity ball) {
        if (!reset && ball.get<slop::Transform>().Position.y >= -15.f)
            return false;
        ball.destruct();
        return true;
    });
    if (game.Camera && input.GetMouseButtonPressed(slop::MouseButton::LEFT))
        ThrowBall(world, game, input);
    if (game.Lift) {
        game.Elapsed += delta;
        game.Lift.get_mut<slop::Transform>().Position.y =
            game.LiftHeight + 1.15f * (1.f - std::cos(game.Elapsed * 1.5f));
    }
}

void RegisterComponents(flecs::world& world) { world.component<Playground>(); }

void RegisterSystems(flecs::world& world) {
    world.system<>().kind<slop::phase::Gameplay>().immediate().run([](flecs::iter& it) {
        slop::GuardCallback(it, [&] {
            auto world = it.world().get_world();
            Update(world, it.delta_time());
        });
    });
}
} // namespace

extern "C" slop::GameModule CreateGameModule() {
    return {.RegisterComponents = RegisterComponents,
            .RegisterPrefabs = nullptr,
            .RegisterSystems = RegisterSystems,
            .OnStart = OnStart};
}
