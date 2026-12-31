#include "test_input.h"
#include "engine/assets/animation_clip.h"
#include "engine/assets/scene.h"
#include "engine/assets/sprite_animation_clip.h"
#include "engine/components/animation_player.h"
#include "engine/components/particle_emitter_2d.h"
#include "engine/components/audio_source.h"
#include "engine/components/button_motion.h"
#include "engine/components/button_style.h"
#include "engine/components/control.h"
#include "engine/components/dropdown.h"
#include "engine/components/slider.h"
#include "engine/components/fly_camera_controller.h"
#include "engine/components/label.h"
#include "engine/components/localized_text.h"
#include "engine/components/scene_2d.h"
#include "engine/components/sprite_animator.h"
#include "engine/components/sprite_renderer.h"
#include "engine/components/stack_layout.h"
#include "engine/components/transform.h"
#include "engine/components/box_collider_2d.h"
#include "engine/components/box_collider_3d.h"
#include "engine/components/capsule_collider_3d.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/joint_3d.h"
#include "engine/components/character_controller_3d.h"
#include "engine/components/sphere_collider_3d.h"
#include "engine/components/circle_collider_2d.h"
#include "engine/components/physics_material_2d.h"
#include "engine/components/physics_material_3d.h"
#include "engine/components/rigid_body_2d.h"
#include "engine/core/logger.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/pipeline.h"
#include "engine/input/input.h"
#include "engine/localization/localization.h"
#include "engine/modules/modules.h"
#include "engine/physics/overlap_2d.h"
#include "engine/physics/overlap_3d.h"
#include "engine/physics/physics_debug_draw_2d.h"
#include "engine/physics/physics_debug_draw_3d.h"
#include "engine/physics/raycast_2d.h"
#include "engine/physics/raycast_3d.h"
#include "engine/physics/physics_world_2d.h"
#include "engine/physics/physics_world_3d.h"
#include "engine/physics/physics_body_2d.h"
#include "engine/physics/physics_body_3d.h"
#include "engine/renderer/canvas_2d.h"
#include "engine/renderer/particle_system_2d.h"
#include "engine/systems/ui_input_system.h"
#include "engine/systems/ui_layout_system.h"
#include "engine/systems/ui_render_system.h"

#include <algorithm>
#include <box2d/box2d.h>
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

void PhysicsWorld3DLifetime() {
    constexpr glm::vec3 earth{0, -9.81f, 0};
    constexpr glm::vec3 custom{1, -2, 3};
    {
        flecs::world first;
        first.import<Physics2DModule>();
        CHECK(!first.has<PhysicsWorld3D>());
        first.import<Physics3DModule>();
        CHECK(first.get<PhysicsWorld3D>().GetGravity() == earth);
        first.get_mut<PhysicsWorld3D>().SetGravity(custom);
        first.import<Physics3DModule>();
        CHECK(first.get<PhysicsWorld3D>().GetGravity() == custom);
        CHECK(b2World_IsValid(first.get<PhysicsWorld2D>().GetId()));

        {
            flecs::world second;
            second.import<Physics3DModule>();
            CHECK(!second.has<PhysicsWorld2D>());
            CHECK(second.get<PhysicsWorld3D>().GetGravity() == earth);
            second.get_mut<PhysicsWorld3D>().SetGravity({0, 0, 0});
            CHECK(first.get<PhysicsWorld3D>().GetGravity() == custom);
        }
        RunFrame(first, 0);
        CHECK(first.get<PhysicsWorld3D>().GetGravity() == custom);
    }

    // All previous worlds were destroyed. Jolt must be able to register again.
    flecs::world fresh;
    fresh.import<Physics3DModule>();
    CHECK(fresh.get<PhysicsWorld3D>().GetGravity() == earth);
}

void PhysicsWorldLifetime() {
    flecs::world first;
    first.import<CoreModule>();
    CHECK(!first.has<PhysicsWorld2D>());

    first.import<Physics2DModule>();
    const auto id = first.get<PhysicsWorld2D>().GetId();
    CHECK(b2World_IsValid(id));
    first.import<Physics2DModule>();
    CHECK(b2StoreWorldId(first.get<PhysicsWorld2D>().GetId()) == b2StoreWorldId(id));

    b2WorldId other{};
    {
        flecs::world second;
        second.import<Physics2DModule>();
        other = second.get<PhysicsWorld2D>().GetId();
        CHECK(b2World_IsValid(other));
        CHECK(b2StoreWorldId(other) != b2StoreWorldId(id));
        RunFrame(second, 0);
    }
    CHECK(!b2World_IsValid(other));
    CHECK(b2World_IsValid(id));
}

void PhysicsBody3DLifetime() {
    flecs::world world;
    auto existing = world.entity().add<Transform>().add<RigidBody3D>().add<BoxCollider3D>();
    world.import<Physics3DModule>();
    auto& system = PhysicsBody3D::System(world.get_mut<PhysicsWorld3D>());
    const auto& bodies = system.GetBodyInterface();
    CHECK(system.GetNumBodies() == 1);
    const auto stationary = existing.get<PhysicsBody3D>().Body;
    CHECK(bodies.IsAdded(stationary));
    CHECK(bodies.GetMotionType(stationary) == JPH::EMotionType::Static);
    CHECK(bodies.GetObjectLayer(stationary) == PhysicsBody3D::Stationary);
    existing.destruct();
    CHECK(system.GetNumBodies() == 0);

    auto entity = world.entity().set<Transform>({.Position = {1, 2, 3}, .Scale = {2, 1, 3}});
    entity.set<RigidBody3D>({.Type = BodyType::DYNAMIC, .Mass = 4, .GravityScale = .5f});
    CHECK(system.GetNumBodies() == 0);
    entity.set<BoxCollider3D>({.Size = {2, 4, 2}, .Offset = {1, 0, 0}});
    const auto id = entity.get<PhysicsBody3D>().Body;
    CHECK(system.GetNumBodies() == 1);
    CHECK(bodies.GetUserData(id) == entity.id());
    CHECK(bodies.GetMotionType(id) == JPH::EMotionType::Dynamic);
    CHECK(bodies.GetObjectLayer(id) == PhysicsBody3D::Moving);
    CHECK(bodies.GetGravityFactor(id) == .5f);
    CHECK(bodies.GetPosition(id) == JPH::RVec3(1, 2, 3));
    CHECK(bodies.GetCenterOfMassPosition(id) == JPH::RVec3(3, 2, 3));
    CHECK(bodies.GetShape(id)->GetLocalBounds().GetExtent() == JPH::Vec3(2, 2, 3));
    {
        JPH::BodyLockRead lock(system.GetBodyLockInterface(), id);
        CHECK(lock.Succeeded());
        CHECK(lock.GetBody().GetMotionProperties()->GetInverseMass() == .25f);
    }
    entity.get_mut<Transform>().Position.y = 5;
    entity.modified<Transform>();
    CHECK(entity.get<PhysicsBody3D>().Body == id);
    CHECK(bodies.GetPosition(id).GetY() == 5);
    entity.set<RigidBody3D>({.Type = BodyType::KINEMATIC});
    entity.set<BoxCollider3D>({.IsTrigger = true});
    const auto sensor = entity.get<PhysicsBody3D>().Body;
    CHECK(bodies.GetMotionType(sensor) == JPH::EMotionType::Kinematic);
    {
        JPH::BodyLockRead lock(system.GetBodyLockInterface(), sensor);
        CHECK(lock.Succeeded() && lock.GetBody().IsSensor());
    }
    entity.set<BoxCollider3D>({.Size = {1, 0, 1}});
    CHECK(system.GetNumBodies() == 0);
    entity.set<BoxCollider3D>({});
    CHECK(system.GetNumBodies() == 1);
    entity.remove<BoxCollider3D>();
    CHECK(!entity.has<PhysicsBody3D>() && system.GetNumBodies() == 0);
    entity.add<BoxCollider3D>().remove<RigidBody3D>();
    CHECK(!entity.has<PhysicsBody3D>() && system.GetNumBodies() == 0);
    entity.add<RigidBody3D>().remove<Transform>();
    CHECK(!entity.has<PhysicsBody3D>() && system.GetNumBodies() == 0);

    auto deferred = world.entity();
    world.readonly_begin();
    world.get_stage(0).entity(deferred.id())
        .add<BoxCollider3D>()
        .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
        .set<Transform>({.Position = {0, 7, 0}});
    world.readonly_end();
    CHECK(system.GetNumBodies() == 1);
    CHECK(bodies.GetPosition(deferred.get<PhysicsBody3D>().Body).GetY() == 7);
    deferred.clear();
    CHECK(system.GetNumBodies() == 0);

    auto parent = world.entity().set<Transform>({.Position = {3, 0, 0}});
    auto child = AddChild(parent).add<RigidBody3D>().add<BoxCollider3D>().set<Transform>(
        {.Position = {2, 0, 0}});
    CHECK(bodies.GetPosition(child.get<PhysicsBody3D>().Body).GetX() == 5);
    child.get_mut<Transform>().Scale = {-2, 1, 3};
    child.modified<Transform>();
    CHECK(bodies.GetShape(child.get<PhysicsBody3D>().Body)->GetLocalBounds().GetExtent() ==
          JPH::Vec3(1, .5f, 1.5f));
    child.set<RigidBody3D>({.Type = BodyType::DYNAMIC, .Mass = 0});
    CHECK(system.GetNumBodies() == 0);
    child.set<RigidBody3D>({.Type = BodyType::DYNAMIC, .Mass = 2});
    CHECK(system.GetNumBodies() == 1);
}

void Physics3DScene() {
    SceneDefinition scene{"Physics", {{"crate", "Crate", "", {}}}};
    scene.Entities.front().Components = {
        {"BoxCollider3D", {}}, {"RigidBody3D", {{"Type", std::string("DYNAMIC")}}}};
    for (bool physics_first : {true, false}) {
        flecs::world world;
        if (physics_first)
            world.import<Physics3DModule>();
        auto crate = scene.Instantiate(world).Find("crate");
        CHECK(crate.get<RigidBody3D>().Type == BodyType::DYNAMIC);
        if (!physics_first) {
            CHECK(!crate.has<PhysicsBody3D>());
            world.import<Physics3DModule>();
        }
        CHECK(crate.has<PhysicsBody3D>());
        RunFrame(world, 1.f / 30);
        CHECK(crate.get<Transform>().Position.y < 0.f);
    }
}

void Physics3DMaterial() {
    flecs::world world;
    world.import<Physics3DModule>();
    auto& system = PhysicsBody3D::System(world.get_mut<PhysicsWorld3D>());
    const auto& bodies = system.GetBodyInterface();
    auto ball = world.entity()
                    .set<PhysicsMaterial3D>({.Friction = .4f, .Restitution = .8f})
                    .add<Transform>()
                    .add<SphereCollider3D>()
                    .set<RigidBody3D>({.Type = BodyType::DYNAMIC});
    const auto id = ball.get<PhysicsBody3D>().Body;
    CHECK(bodies.GetFriction(id) == .4f && bodies.GetRestitution(id) == .8f);
    ball.emit<ApplyImpulse3D>({{3, 0, 0}});
    ball.set<PhysicsMaterial3D>({.Friction = -1, .Restitution = 2});
    CHECK(bodies.GetFriction(id) == 0 && bodies.GetRestitution(id) == 1);
    ball.remove<PhysicsMaterial3D>();
    CHECK(ball.get<PhysicsBody3D>().Body == id && bodies.GetLinearVelocity(id).GetX() == 3);
    CHECK(bodies.GetFriction(id) == .2f && bodies.GetRestitution(id) == 0);
    ball.set<PhysicsMaterial3D>({.Friction = .7f, .Restitution = .5f});
    ball.set<SphereCollider3D>({.Radius = .25f});
    const auto rebuilt = ball.get<PhysicsBody3D>().Body;
    CHECK(bodies.GetFriction(rebuilt) == .7f && bodies.GetRestitution(rebuilt) == .5f);
}

void Physics3DCollisions() {
    for (bool trigger : {false, true}) {
        flecs::world world;
        world.import<Physics3DModule>();
        auto floor = world.entity().add<Transform>().add<RigidBody3D>().set<BoxCollider3D>(
            {.IsTrigger = trigger});
        auto ball = world.entity()
                        .set<Transform>({.Position = {0, .99f, 0}})
                        .add<SphereCollider3D>()
                        .set<RigidBody3D>({.Type = BodyType::DYNAMIC});
        int enters = 0, exits = 0;
        for (auto self : {floor, ball}) {
            auto other = self == floor ? ball : floor;
            self.observe<CollisionEnter3D>([&, other](const CollisionEnter3D& hit) {
                CHECK(hit.Other == other);
                ++enters;
            });
            self.observe<CollisionExit3D>([&, other](const CollisionExit3D& hit) {
                CHECK(hit.Other == other);
                ++exits;
            });
        }
        for (int i = 0; i < 5; ++i)
            RunFrame(world, 1.f / 30);
        if (trigger) {
            RunFrame(world, .25f);
            RunFrame(world, .25f);
            CHECK(enters == 0 && exits == 0);
            continue;
        }
        CHECK(enters == 2 && exits == 0);
        ball.emit<ApplyImpulse3D>({{0, 3, 0}});
        RunFrame(world, .1f);
        CHECK(enters == 2 && exits == 2);
        for (int i = 0; i < 18; ++i)
            RunFrame(world, 1.f / 30);
        CHECK(enters == 4 && exits == 2);
        ball.destruct();
        RunFrame(world, 1.f / 30);
        CHECK(exits == 2);
    }
}

void Physics3DTriggers() {
    for (bool visitor_is_trigger : {false, true}) {
        flecs::world world;
        world.import<Physics3DModule>();
        auto zone = world.entity()
                        .add<Transform>()
                        .add<RigidBody3D>()
                        .set<BoxCollider3D>({.IsTrigger = true});
        auto ball = world.entity()
                        .set<Transform>({.Position = {-2, 0, 0}})
                        .set<SphereCollider3D>({.IsTrigger = visitor_is_trigger})
                        .set<RigidBody3D>({.Type = BodyType::DYNAMIC, .GravityScale = 0});
        int enters[2]{}, exits[2]{};
        for (int i = 0; i < 2; ++i) {
            auto self = i == 0 ? zone : ball;
            auto other = i == 0 ? ball : zone;
            self.observe<TriggerEnter3D>([&, i, other](const TriggerEnter3D& hit) {
                CHECK(hit.Other == other);
                ++enters[i];
            });
            self.observe<TriggerExit3D>([&, i, other](const TriggerExit3D& hit) {
                CHECK(hit.Other == other);
                ++exits[i];
            });
            self.observe<CollisionEnter3D>([](const CollisionEnter3D&) { CHECK(false); });
            self.observe<CollisionExit3D>([](const CollisionExit3D&) { CHECK(false); });
        }
        ball.emit<ApplyImpulse3D>({{4, 0, 0}});
        for (int i = 0; i < 15; ++i)
            RunFrame(world, 1.f / 30);
        CHECK(enters[0] == 1 && enters[1] == 1);
        CHECK(exits[0] == 0 && exits[1] == 0);
        for (int i = 0; i < 15; ++i)
            RunFrame(world, 1.f / 30);
        CHECK(enters[0] == 1 && enters[1] == 1);
        CHECK(exits[0] == 1 && exits[1] == 1);
        CHECK(std::abs(ball.get<Transform>().Position.x - 2.f) < .001f);
    }
}

void Physics3DFiltering() {
    constexpr std::uint64_t player = 1ULL << 63;
    constexpr std::uint64_t wall = 1ULL << 1;
    for (bool trigger : {false, true}) {
        flecs::world world;
        world.import<Physics3DModule>();
        auto zone = world.entity()
                        .add<Transform>()
                        .add<RigidBody3D>()
                        .set<BoxCollider3D>({.IsTrigger = trigger, .Filter = {wall, 0}});
        auto ball = world.entity()
                        .add<Transform>()
                        .set<RigidBody3D>({.Type = BodyType::DYNAMIC, .GravityScale = 0})
                        .set<SphereCollider3D>({.Filter = {player, wall}});
        int contacts = 0, overlaps = 0;
        ball.observe<CollisionEnter3D>([&](const CollisionEnter3D&) { ++contacts; });
        ball.observe<TriggerEnter3D>([&](const TriggerEnter3D&) { ++overlaps; });
        RunFrame(world, 1.f / 30);
        CHECK(contacts == 0 && overlaps == 0);
        CHECK(ball.get<Transform>().Position == glm::vec3(0));

        // Allow the player on the box, but exclude the wall on the ball.
        ball.get_mut<SphereCollider3D>().Filter.Mask = player;
        ball.modified<SphereCollider3D>();
        zone.get_mut<BoxCollider3D>().Filter.Mask = player;
        zone.modified<BoxCollider3D>();
        RunFrame(world, 1.f / 30);
        CHECK(contacts == 0 && overlaps == 0);

        // Default category 1 is still excluded by the box's mask.
        ball.set<SphereCollider3D>({});
        RunFrame(world, 1.f / 30);
        CHECK(contacts == 0 && overlaps == 0);

        ball.set<SphereCollider3D>({.Filter = {player, player | wall}});
        RunFrame(world, 1.f / 30);
        CHECK(contacts == (trigger ? 0 : 1));
        CHECK(overlaps == (trigger ? 1 : 0));
    }
}

void Physics3DRaycast() {
    flecs::world world;
    constexpr glm::vec3 from{1, 2, 10}, to{1, 2, -10};
    CHECK(!Raycast3D(world, from, to));
    world.import<Physics3DModule>();
    CHECK(!Raycast3D(world, from, to));
    auto wall = world.entity()
                    .set<Transform>({.Position = {1, 2, -4}})
                    .add<RigidBody3D>()
                    .set<BoxCollider3D>({.Size = {2, 2, 2}});
    auto zone = world.entity()
                    .set<Transform>({.Position = {1, 2, 4}})
                    .add<RigidBody3D>()
                    .set<SphereCollider3D>({.Radius = 1, .IsTrigger = true, .Filter = {2, 1}});
    const auto hit = Raycast3D(world, from, to);
    CHECK(hit && hit->Entity == zone);
    CHECK(glm::distance(hit->Point, glm::vec3(1, 2, 5)) < .001f);
    CHECK(glm::distance(hit->Normal, glm::vec3(0, 0, 1)) < .001f);
    CHECK(std::abs(hit->Distance - 5.f) < .001f);
    const auto solid = Raycast3D(world, from, to, {.Mask = 1});
    CHECK(solid && solid->Entity == wall && std::abs(solid->Distance - 13.f) < .001f);
    CHECK(!Raycast3D(world, from, to, {.Category = 4, .Mask = 2}));
    CHECK(!Raycast3D(world, from, from));
    CHECK(!Raycast3D(world, from, {1, 2, 6}));
    const auto inside = Raycast3D(world, {1, 2, 4}, to);
    CHECK(inside && inside->Entity == wall);
    zone.destruct();
    const auto remaining = Raycast3D(world, from, to);
    CHECK(remaining && remaining->Entity == wall);
}

void Physics3DShapeCasts() {
    flecs::world world;
    constexpr glm::vec3 from{1, 2, 10}, to{1, 2, -10};
    CHECK(!SphereCast3D(world, from, to, .5f));
    world.import<Physics3DModule>();
    auto wall = world.entity()
                    .set<Transform>({.Position = {1, 2, -4}})
                    .add<RigidBody3D>()
                    .set<BoxCollider3D>({.Size = {2, 2, 2}});
    auto zone = world.entity()
                    .set<Transform>({.Position = {1, 2, 4}})
                    .add<RigidBody3D>()
                    .set<SphereCollider3D>({.Radius = 1, .IsTrigger = true, .Filter = {2, 1}});
    const auto sphere = SphereCast3D(world, from, to, .5f);
    CHECK(sphere && sphere->Entity == zone);
    CHECK(std::abs(sphere->Distance - 4.5f) < .01f);
    CHECK(glm::distance(sphere->Point, glm::vec3(1, 2, 5)) < .01f);
    CHECK(glm::distance(sphere->Normal, glm::vec3(0, 0, 1)) < .01f);

    const auto box = BoxCast3D(world, from, to, {1, 1, 2}, {.Mask = 1});
    CHECK(box && box->Entity == wall);
    CHECK(std::abs(box->Distance - 12.f) < .01f);
    CHECK(std::abs(box->Point.z + 3.f) < .01f);
    CHECK(glm::distance(box->Normal, glm::vec3(0, 0, 1)) < .01f);
    CHECK(!SphereCast3D(world, from, to, .5f, {.Category = 4, .Mask = 2}));
    CHECK(!BoxCast3D(world, from, from, {1, 1, 1}));
    CHECK(!BoxCast3D(world, from, to, {1, 0, 1}));
    CHECK(!SphereCast3D(world, from, to, -1));
    const auto inside = SphereCast3D(world, {1, 2, 4}, to, .5f);
    CHECK(inside && inside->Entity == wall);

    constexpr glm::vec3 high{1, 3.25f, 10}, low{1, 3.25f, -10};
    CHECK(!Raycast3D(world, high, low));
    const auto edge = BoxCast3D(world, high, low, {1, 1, 1}, {.Mask = 1});
    CHECK(edge && edge->Entity == wall);
}

void Physics3DOverlaps() {
    flecs::world world;
    constexpr glm::vec3 center{10, 5, -2};
    CHECK(OverlapSphere3D(world, center, 1).empty());
    world.import<Physics3DModule>();
    auto target = world.entity()
                      .set<Transform>({.Position = center})
                      .add<RigidBody3D>()
                      .add<BoxCollider3D>();
    auto trigger = world.entity()
                       .set<Transform>({.Position = {10, 5, -.75f}})
                       .add<RigidBody3D>()
                       .set<SphereCollider3D>({.Radius = .5f, .IsTrigger = true, .Filter = {2, 1}});
    const auto hits = OverlapSphere3D(world, center, 1);
    CHECK(hits.size() == 2);
    CHECK(std::ranges::count(hits, target) == 1);
    CHECK(std::ranges::count(hits, trigger) == 1);
    const auto solids = OverlapBox3D(world, center, {1, 1, 2}, {.Mask = 1});
    CHECK(solids.size() == 1 && solids.front() == target);
    CHECK(OverlapSphere3D(world, center, 1, {.Category = 4, .Mask = 2}).empty());
    CHECK(OverlapBox3D(world, center, {4, 4, 1}, {.Mask = 2}).empty());
    // Bounds overlap at a corner, but neither query touches the sphere.
    CHECK(OverlapSphere3D(world, {10, 5.75f, 0}, .5f).empty());
    CHECK(OverlapBox3D(world, {10, 5.75f, 0}, {.6f, .6f, .6f}).empty());
    CHECK(OverlapBox3D(world, center, {1, 1, 0}).empty());
    CHECK(OverlapSphere3D(world, center, -1).empty());
    target.destruct();
    CHECK(OverlapBox3D(world, center, {1, 1, 2}, {.Mask = 1}).empty());
}

void Physics3DSlideAndBounce() {
    flecs::world world;
    world.import<Physics3DModule>();
    world.entity()
        .set<Transform>({.Position = {0, -.5f, 0}})
        .add<RigidBody3D>()
        .set<BoxCollider3D>({.Size = {30, 1, 10}})
        .set<PhysicsMaterial3D>({.Friction = 1});
    auto slide = [&](float z, float friction) {
        auto box = world.entity()
                       .set<Transform>({.Position = {0, .5f, z}})
                       .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
                       .add<BoxCollider3D>()
                       .set<PhysicsMaterial3D>({.Friction = friction});
        box.emit<ApplyImpulse3D>({{3, 0, 0}});
        return box;
    };
    auto drop = [&](float z, float restitution) {
        return world.entity()
            .set<Transform>({.Position = {-4, 3.5f, z}})
            .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
            .add<SphereCollider3D>()
            .set<PhysicsMaterial3D>({.Restitution = restitution});
    };
    const auto ice = slide(-2, 0);
    const auto rough = slide(2, 1);
    const auto soft = drop(-2, 0);
    const auto rubber = drop(2, .9f);
    for (int i = 0; i < 90; ++i)
        RunFrame(world, 1.f / 60);
    CHECK(ice.get<Transform>().Position.x > 4.f);
    CHECK(rough.get<Transform>().Position.x < 1.f);
    CHECK(std::abs(soft.get<Transform>().Position.y - .5f) < .05f);
    CHECK(rubber.get<Transform>().Position.y > 2.f);
}

void Physics3DCharacter() {
    flecs::world world;
    world.import<Physics3DModule>();
    auto floor = world.entity()
                     .set<Transform>({.Position = {0, -.5f, 0}})
                     .add<RigidBody3D>()
                     .set<BoxCollider3D>({.Size = {20, 1, 20}});
    world.entity()
        .set<Transform>({.Position = {2, 2, 0}})
        .add<RigidBody3D>()
        .set<BoxCollider3D>({.Size = {1, 4, 12}});
    auto e = world.entity()
                 .set<Transform>({.Position = {0, 3, 0}})
                 .set<CharacterController3D>({.Radius = .4f, .Height = 2.f});
    auto advance = [&](int n) {
        for (int i = 0; i < n; ++i)
            RunFrame(world, 1.f / 60);
    };
    advance(90);
    CHECK(e.get<CharacterController3D>().Grounded);
    CHECK(std::abs(e.get<Transform>().Position.y) < .01f);
    e.get_mut<CharacterController3D>().JumpSpeed = 5.f;
    RunFrame(world, 0.f);
    CHECK(e.get<CharacterController3D>().JumpSpeed == 5.f);
    advance(15);
    CHECK(!e.get<CharacterController3D>().Grounded && e.get<Transform>().Position.y > .8f);
    CHECK(e.get<CharacterController3D>().JumpSpeed == 0.f);
    e.get_mut<CharacterController3D>().JumpSpeed = 5.f;
    advance(15);
    CHECK(std::abs(e.get<Transform>().Position.y - 1.23f) < .05f);
    advance(40);
    CHECK(e.get<CharacterController3D>().Grounded);
    CHECK(std::abs(e.get<Transform>().Position.y) < .01f);
    e.get_mut<CharacterController3D>().DesiredVelocity = {3, 1};
    advance(60);
    auto p = e.get<Transform>().Position;
    CHECK(p.x > 1 && p.x <= 1.11f && std::abs(p.z - 1.f) < .02f);
    e.get_mut<CharacterController3D>().DesiredVelocity = {};
    advance(15);
    CHECK(glm::distance(e.get<Transform>().Position, p) < .01f);
    e.remove<CharacterController3D>();
    e.set<Transform>({.Position = {-2, 0, 0}});
    e.set<CharacterController3D>({.DesiredVelocity = {1, 0}});
    RunFrame(world, .1f);
    CHECK(std::abs(e.get<Transform>().Position.x + 1.9f) < .01f);
    floor.destruct();
    advance(30);
    CHECK(!e.get<CharacterController3D>().Grounded && e.get<Transform>().Position.y < -1);
}

void Physics3DJoints() {
    for (auto type : {JointType3D::FIXED, JointType3D::HINGE, JointType3D::SWING_TWIST}) {
        flecs::world world;
        world.import<Physics3DModule>();
        auto& physics = world.get_mut<PhysicsWorld3D>();
        physics.SetGravity({0, 0, 0});
        auto& system = PhysicsBody3D::System(physics);
        auto parent = world.entity().set<Transform>({.Scale = {2, 1, 1}}).add<RigidBody3D>();
        auto child = world.entity()
                         .set<Transform>({.Position = {1, -1, 0}})
                         .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
                         .set<BoxCollider3D>({.Size = {.3f, 1.6f, .3f}, .Offset = {0, -.2f, 0}});
        const Joint3D joint{.Connected = parent.id(),
                            .Type = type,
                            .ConnectedFrame = {.Anchor = {.5f, 0, 0}},
                            .LocalFrame = {.Anchor = {0, 1, 0}},
                            .MinAngle = -.35f,
                            .MaxAngle = .35f,
                            .SwingHalfAngle = .2f,
                            .VelocitySteps = 20,
                            .PositionSteps = 12};
        child.set<Joint3D>(joint);
        RunFrame(world, 0);
        CHECK(system.GetConstraints().empty());
        parent.set<SphereCollider3D>({.Radius = .1f, .Offset = {-.1f, 0, 0}});
        RunFrame(world, 0);
        CHECK(system.GetConstraints().size() == 1);
        child.emit<ApplyImpulse3D>({{3, 0, 4}});
        float max_twist = 0, max_swing = 0;
        for (int i = 0; i < 90; ++i) {
            RunFrame(world, 1.f / 60);
            const auto& pose = child.get<Transform>();
            const auto point = pose.Position + pose.Rotation * joint.LocalFrame.Anchor;
            CHECK(glm::distance(point, glm::vec3(1, 0, 0)) < .035f);
            const auto arm = pose.Rotation * glm::vec3(0, 1, 0);
            max_twist = std::max(max_twist, std::abs(arm.z));
            max_swing = std::max(max_swing, std::abs(arm.x));
        }
        CHECK(max_twist < .4f && max_swing < .25f);
        CHECK(type == JointType3D::FIXED ? max_twist < .01f : max_twist > .15f);
        CHECK(type == JointType3D::SWING_TWIST ? max_swing > .08f : max_swing < .01f);

        parent.modified<RigidBody3D>();
        CHECK(system.GetConstraints().empty());
        RunFrame(world, 0);
        CHECK(system.GetConstraints().size() == 1);
        child.remove<Joint3D>();
        CHECK(system.GetConstraints().empty());
        child.set<Joint3D>(joint);
        RunFrame(world, 0);
        CHECK(system.GetConstraints().size() == 1);
        parent.destruct();
        RunFrame(world, 1.f / 60);
        CHECK(system.GetConstraints().empty());
    }
}

void Physics3DJointMotors() {
    for (auto type : {JointType3D::HINGE, JointType3D::SWING_TWIST,
                      JointType3D::WORLD_ORIENTATION}) {
        flecs::world world;
        world.import<Physics3DModule>();
        auto& physics = world.get_mut<PhysicsWorld3D>();
        physics.SetGravity({0, 0, 0});
        auto& system = PhysicsBody3D::System(physics);
        auto pivot = world.entity().add<Transform>().add<RigidBody3D>().add<BoxCollider3D>();
        const bool free = type == JointType3D::WORLD_ORIENTATION;
        auto body = world.entity()
                        .set<Transform>({.Position = {2, 0, 0}})
                        .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
                        .set<SphereCollider3D>({.Radius = .25f})
                        .set<Joint3D>({.Connected = free ? 0 : pivot.id(),
                                       .Type = type,
                                       .ConnectedFrame = {.Anchor = {2, 0, 0}}});
        const auto axis = type == JointType3D::SWING_TWIST ? glm::vec3(0, 0, 1)
                                                           : glm::vec3(1, 0, 0);
        auto drive = [&](float angle) {
            const auto target = glm::angleAxis(angle, axis);
            body.set<JointMotor3D>({.Target = target});
            for (int i = 0; i < 60; ++i)
                RunFrame(world, 1.f / 60);
            CHECK(std::abs(glm::dot(body.get<Transform>().Rotation, target)) > .9999f);
            CHECK(system.GetConstraints().size() == 1);
        };
        drive(.6f);
        drive(-.4f);
        body.modified<RigidBody3D>();
        if (free)
            body.emit<ApplyImpulse3D>({{2, 0, 0}});
        RunFrame(world, 1.f / 60);
        CHECK(system.GetConstraints().size() == 1);
        CHECK(!free || body.get<Transform>().Position.x > 2.f);
        body.remove<JointMotor3D>();
        auto& bodies = system.GetBodyInterface();
        bodies.SetAngularVelocity(body.get<PhysicsBody3D>().Body, {2, 0, 0});
        for (int i = 0; i < 10; ++i)
            RunFrame(world, 1.f / 60);
        CHECK(bodies.GetAngularVelocity(body.get<PhysicsBody3D>().Body).GetX() > 1.f);
        CHECK(system.GetConstraints().size() == 1);
    }
}

void Physics3DThrow() {
    flecs::world world;
    world.import<Physics3DModule>();
    auto& physics = world.get_mut<PhysicsWorld3D>();
    physics.SetGravity({0, 0, 0});
    auto& system = PhysicsBody3D::System(physics);
    const auto& bodies = system.GetBodyInterface();
    auto target = world.entity()
                      .set<Transform>({.Position = {0, 0, -1}})
                      .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
                      .set<BoxCollider3D>({.Size = {1, 1, .1f}});
    auto ball = world.entity()
                    .add<SphereCollider3D>()
                    .set<RigidBody3D>({.Type = BodyType::DYNAMIC, .Mass = 2, .Continuous = true})
                    .set<Transform>({.Scale = glm::vec3{.5f}});
    const auto id = ball.get<PhysicsBody3D>().Body;
    CHECK(bodies.GetShape(id)->GetSubType() == JPH::EShapeSubType::Sphere);
    CHECK(bodies.GetShape(id)->GetLocalBounds().GetExtent() == JPH::Vec3(.25f, .25f, .25f));
    ball.emit<ApplyImpulse3D>({{0, 0, -240}});
    CHECK(bodies.GetLinearVelocity(id).GetZ() == -120.f);
    // The sphere travels two meters per step. A discrete test would miss the thin box.
    RunFrame(world, 1.f / 30);
    CHECK(target.get<Transform>().Position.z < -1.1f);
    ball.set<SphereCollider3D>({.Radius = 0});
    CHECK(system.GetNumBodies() == 1);
    ball.set<SphereCollider3D>({.Radius = 1});
    CHECK(system.GetNumBodies() == 2);
    ball.add<BoxCollider3D>();
    CHECK(system.GetNumBodies() == 1);
    ball.remove<BoxCollider3D>();
    CHECK(system.GetNumBodies() == 2);
    ball.remove<SphereCollider3D>();
    CHECK(!ball.has<PhysicsBody3D>() && system.GetNumBodies() == 1);
}

void PhysicsBodyLifetime() {
    flecs::world world;
    auto existing = world.entity().add<Transform>().add<RigidBody2D>().add<BoxCollider2D>();
    CHECK(!existing.has<PhysicsBody2D>());
    world.import<Physics2DModule>();
    CHECK(b2Shape_IsValid(existing.get<PhysicsBody2D>().Box));

    auto entity = world.entity().set<Transform>({.Position = {3, 5, 0}});
    entity.set<RigidBody2D>({.Type = BodyType::DYNAMIC, .GravityScale = .5f});
    const auto body = entity.get<PhysicsBody2D>().Body;
    CHECK(b2Body_GetType(body) == b2_dynamicBody);
    CHECK(b2Body_GetPosition(body).x == 3 && b2Body_GetPosition(body).y == 5);
    CHECK(b2Body_GetGravityScale(body) == .5f);
    CHECK(b2Body_GetShapeCount(body) == 0);
    entity.set<BoxCollider2D>({.Size = {2, 3}, .Offset = {1, 0}});
    const auto box = entity.get<PhysicsBody2D>().Box;
    CHECK(b2Shape_IsValid(box));
    CHECK(b2Shape_GetPolygon(box).centroid.x == 1);
    CHECK(b2Body_GetShapeCount(body) == 1);
    CHECK(std::abs(b2Body_GetMass(body) - 6.f) < .001f);
    entity.set<BoxCollider2D>({.Size = {4, 3}});
    CHECK(b2Body_GetShapeCount(body) == 1);
    CHECK(std::abs(b2Body_GetMass(body) - 12.f) < .001f);
    entity.remove<BoxCollider2D>();
    CHECK(!b2Shape_IsValid(box));
    CHECK(b2Body_IsValid(body) && b2Body_GetShapeCount(body) == 0);
    entity.set<RigidBody2D>({.Type = BodyType::KINEMATIC});
    CHECK(b2Body_GetType(body) == b2_kinematicBody);
    entity.set<BoxCollider2D>({.IsTrigger = true});
    const auto sensor = entity.get<PhysicsBody2D>().Box;
    CHECK(b2Shape_IsSensor(sensor));
    entity.remove<RigidBody2D>();
    CHECK(!entity.has<PhysicsBody2D>() && !b2Body_IsValid(body) && !b2Shape_IsValid(sensor));
    entity.add<RigidBody2D>();
    const auto rebuilt = entity.get<PhysicsBody2D>().Body;
    CHECK(b2Body_GetType(rebuilt) == b2_staticBody && b2Body_GetShapeCount(rebuilt) == 1);
    entity.remove<Transform>();
    CHECK(!entity.has<PhysicsBody2D>() && !b2Body_IsValid(rebuilt));

    auto parent = world.entity().set<Transform>({.Position = {4, 0, 0}});
    entity.child_of(parent).set<Transform>({.Position = {1, 0, 0}});
    const auto runtime = entity.get<PhysicsBody2D>();
    CHECK(b2Body_GetPosition(runtime.Body).x == 5);
    entity.destruct();
    CHECK(!b2Body_IsValid(runtime.Body) && !b2Shape_IsValid(runtime.Box));

    auto deferred = world.entity();
    world.readonly_begin();
    world.get_stage(0)
        .entity(deferred.id())
        .set<BoxCollider2D>({.Size = {2, 1}})
        .set<RigidBody2D>({.Type = BodyType::DYNAMIC})
        .set<Transform>({.Position = {0, 7, 0}, .Scale = {2, 3, 1}});
    world.readonly_end();
    const auto deferred_body = deferred.get<PhysicsBody2D>().Body;
    CHECK(b2Body_GetPosition(deferred_body).y == 7);
    CHECK(b2Body_GetShapeCount(deferred_body) == 1);
    CHECK(std::abs(b2Body_GetMass(deferred_body) - 12.f) < .001f);
    deferred.set<BoxCollider2D>({.Size = {0, 1}});
    CHECK(b2Body_GetShapeCount(deferred_body) == 0);
    deferred.set<BoxCollider2D>({.Size = {1, 1}});
    CHECK(b2Body_GetShapeCount(deferred_body) == 1);
    deferred.set<BoxCollider2D>({.IsTrigger = true});
    CHECK(b2Body_GetShapeCount(deferred_body) == 1);
    CHECK(b2Shape_IsSensor(deferred.get<PhysicsBody2D>().Box));
    deferred.clear();
    CHECK(!b2Body_IsValid(deferred_body));
}

void Physics3DFixedStep() {
    auto drop = [](int fps) {
        flecs::world world;
        world.import<Physics3DModule>();
        auto floor = world.entity().add<Transform>().add<RigidBody3D>().set<BoxCollider3D>(
            {.Size = {8, 1, 8}});
        floor.get_mut<Transform>().Position.y = -.5f;
        auto box = world.entity()
                       .set<Transform>({.Position = {0, 4, 2}})
                       .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
                       .add<BoxCollider3D>();
        RunFrame(world, 0);
        CHECK(box.get<Transform>().Position.y == 4);
        for (int i = 0; i < fps / 2; ++i)
            RunFrame(world, 1.f / fps);
        const float midway = box.get<Transform>().Position.y;
        CHECK(midway > 2.7f && midway < 2.8f);
        CHECK(box.get<Transform>().WorldMatrix[3].y == midway);
        for (int i = fps / 2; i < fps * 3; ++i)
            RunFrame(world, 1.f / fps);
        const auto& pose = box.get<Transform>();
        CHECK(std::abs(pose.Position.y - .5f) < .03f);
        CHECK(std::abs(pose.Position.z - 2) < .02f);
        return midway;
    };
    const float expected = drop(60);
    CHECK(drop(30) == expected);
    CHECK(drop(120) == expected);

    flecs::world world;
    world.import<Physics3DModule>();
    auto& bodies = PhysicsBody3D::System(world.get_mut<PhysicsWorld3D>()).GetBodyInterface();
    auto parent = world.entity().set<Transform>({.Position = {1, 2, 0}, .Scale = {2, 2, 2}});
    auto child = AddChild(parent)
                     .add<Transform>()
                     .set<RigidBody3D>({.Type = BodyType::DYNAMIC, .GravityScale = 0})
                     .add<BoxCollider3D>();
    const auto id = child.get<PhysicsBody3D>().Body;
    bodies.SetLinearAndAngularVelocity(id, {6, 0, 0}, {0, 0, 3});
    RunFrame(world, 1.f / 120);
    CHECK(child.get<Transform>().Position.x == 0);
    RunFrame(world, 1.f / 120);
    const auto& pose = child.get<Transform>();
    CHECK(std::abs(pose.Position.x - .05f) < .001f);
    CHECK(std::abs(pose.WorldMatrix[3].x - 1.1f) < .001f);
    CHECK(std::abs(glm::eulerAngles(pose.Rotation).z - .05f) < .001f);
    RunFrame(world, 1.f);
    CHECK(std::abs(pose.WorldMatrix[3].x - 2.6f) < .001f);
}

void Physics3DTransformOwnership() {
    const AnimationClip lift({AnimationTrack<float>("Transform.Position.y", {{0, 0}, {1, 2}})});
    AnimationLibrary clips;
    clips.AddClip("Lift", lift);
    for (int fps : {30, 60, 120}) {
        flecs::world world;
        world.import<AnimationModule>();
        world.import<Physics3DModule>();
        auto platform = world.entity()
                            .add<Transform>()
                            .set<RigidBody3D>({.Type = BodyType::KINEMATIC})
                            .set<BoxCollider3D>({.Size = {5, 1, 5}})
                            .emplace<AnimationPlayer>(clips);
        platform.get_mut<AnimationPlayer>().Play("Lift");
        auto rider = world.entity()
                         .set<Transform>({.Position = {0, 1, 0}})
                         .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
                         .add<BoxCollider3D>();
        const auto& bodies =
            PhysicsBody3D::System(world.get_mut<PhysicsWorld3D>()).GetBodyInterface();
        const auto id = platform.get<PhysicsBody3D>().Body;
        for (int i = 0; i < fps / 2; ++i) {
            RunFrame(world, 1.f / fps);
            if (fps == 120 && i == 0)
                CHECK(bodies.GetPosition(id).GetY() == 0);
        }
        CHECK(std::abs(bodies.GetPosition(id).GetY() - 1) < .001f);
        CHECK(std::abs(bodies.GetLinearVelocity(id).GetY() - 2) < .001f);
        CHECK(std::abs(rider.get<Transform>().Position.y - 2) < .05f);
        platform.get_mut<AnimationPlayer>().Pause();
        rider.set<Transform>({.Position = {50, 100, 0}});
        RunFrame(world, 1.f / 60);
        CHECK(std::abs(rider.get<Transform>().Position.x) < .01f);
        CHECK(std::abs(bodies.GetLinearVelocity(id).GetY()) < .001f);
        platform.set<Transform>({.Position = {.1f, 1, 0}});
        RunFrame(world, 1.f / 60);
        CHECK(std::abs(bodies.GetLinearVelocity(id).GetX() - 6) < .001f);
    }
}

void PhysicsFixedStep() {
    auto drop = [](int fps) {
        flecs::world world;
        world.import<Physics2DModule>();
        const auto& scene =
            world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
        world.entity()
            .set<Transform>({.Position = {0, -.5f, 0}})
            .add<RigidBody2D>()
            .set<BoxCollider2D>({.Size = {8, 1}});
        auto box = world.entity()
                       .set<Transform>({.Position = {0, 4, 2}})
                       .set<RigidBody2D>({.Type = BodyType::DYNAMIC})
                       .add<BoxCollider2D>()
                       .add<Rectangle2D>();

        RunFrame(world, 0);
        CHECK(box.get<Transform>().Position.y == 4);
        for (int i = 0; i < fps / 2; ++i)
            RunFrame(world, 1.f / fps);
        const float midway = box.get<Transform>().Position.y;
        CHECK(midway > 2.7f && midway < 2.8f);
        CHECK(scene.SpriteItems.size() == 1);
        CHECK(scene.SpriteItems.front().ModelToWorld[3].y == midway);
        for (int i = fps / 2; i < fps * 3; ++i)
            RunFrame(world, 1.f / fps);
        const auto& t = box.get<Transform>();
        CHECK(std::abs(t.Position.y - .5f) < .02f);
        CHECK(t.Position.z == 2);
        return midway;
    };
    const float expected = drop(60);
    CHECK(drop(30) == expected);
    CHECK(drop(120) == expected);

    flecs::world world;
    world.import<Physics2DModule>();
    auto parent = world.entity().set<Transform>({.Position = {1, 2, 0}, .Scale = {2, 2, 1}});
    auto child = AddChild(parent).add<Transform>().set<RigidBody2D>(
        {.Type = BodyType::DYNAMIC, .GravityScale = 0});
    const auto body = child.get<PhysicsBody2D>().Body;
    b2Body_SetLinearVelocity(body, {6, 0});
    b2Body_SetAngularVelocity(body, 3);
    RunFrame(world, 1.f / 120);
    CHECK(child.get<Transform>().Position.x == 0);
    RunFrame(world, 1.f / 120);
    const auto& pose = child.get<Transform>();
    CHECK(std::abs(pose.Position.x - .05f) < .001f);
    CHECK(std::abs(pose.WorldMatrix[3].x - 1.1f) < .001f);
    CHECK(std::abs(glm::eulerAngles(pose.Rotation).z - .05f) < .001f);
}

void PhysicsTransformOwnership() {
    const AnimationClip lift({AnimationTrack<float>("Transform.Position.y", {{0, 0}, {1, 2}})});
    const AnimationClip visual({
        AnimationTrack<float>("Transform.Position.x", {{0, 0}, {1, 10}}),
        AnimationTrack<float>("Visual/Transform.Position.x", {{0, 0}, {1, 1}}),
    });
    AnimationLibrary clips;
    clips.AddClip("Lift", lift);
    clips.AddClip("Visual", visual);

    for (int fps : {30, 60, 120}) {
        flecs::world world;
        world.import<AnimationModule>();
        world.import<Physics2DModule>();
        auto platform = world.entity()
                            .add<Transform>()
                            .set<RigidBody2D>({.Type = BodyType::KINEMATIC})
                            .set<BoxCollider2D>({.Size = {5, 1}})
                            .emplace<AnimationPlayer>(clips);
        platform.get_mut<AnimationPlayer>().Play("Lift");
        auto rider = world.entity()
                         .set<Transform>({.Position = {0, 1, 0}})
                         .set<RigidBody2D>({.Type = BodyType::DYNAMIC})
                         .add<BoxCollider2D>()
                         .emplace<AnimationPlayer>(clips);
        auto child = AddChild(rider).set_name("Visual").add<Transform>();
        rider.get_mut<AnimationPlayer>().Play("Visual");
        const auto body = platform.get<PhysicsBody2D>().Body;
        for (int i = 0; i < fps / 2; ++i) {
            RunFrame(world, 1.f / fps);
            if (fps == 120 && i == 0) {
                CHECK(platform.get<Transform>().Position.y > 0);
                CHECK(b2Body_GetPosition(body).y == 0);
            }
        }
        CHECK(std::abs(b2Body_GetPosition(body).y - 1) < .001f);
        CHECK(std::abs(b2Body_GetLinearVelocity(body).y - 2) < .001f);
        CHECK(std::abs(rider.get<Transform>().Position.y - 2) < .03f);
        CHECK(std::abs(rider.get<Transform>().Position.x) < .01f);
        CHECK(std::abs(child.get<Transform>().WorldMatrix[3].x - .5f) < .01f);

        platform.get_mut<AnimationPlayer>().Pause();
        rider.get_mut<AnimationPlayer>().Pause();
        rider.set<Transform>({.Position = {50, 100, 0}});
        CHECK(std::abs(b2Body_GetPosition(rider.get<PhysicsBody2D>().Body).x) < .01f);
        RunFrame(world, 1.f / 60);
        CHECK(std::abs(rider.get<Transform>().Position.x) < .01f);
        CHECK(std::abs(b2Body_GetLinearVelocity(body).y) < .001f);

        platform.get_mut<Transform>().Position.x = .1f;
        RunFrame(world, 1.f / 60);
        CHECK(std::abs(b2Body_GetPosition(body).x - .1f) < .001f);
        CHECK(std::abs(b2Body_GetLinearVelocity(body).x - 6) < .001f);
    }
}

void PhysicsGameplaySpawn() {
    flecs::world world;
    world.import<Physics2DModule>();
    flecs::entity box;
    world.system<>().kind<phase::Gameplay>().immediate().run([&](flecs::iter&) {
        if (box)
            return;
        box = world.entity()
                  .set<Transform>({.Position = {2, 3, 0}})
                  .set<RigidBody2D>({.Type = BodyType::DYNAMIC, .GravityScale = 0})
                  .add<BoxCollider2D>();
        box.set<Transform>({.Position = {100, 100, 0}, .Scale = {2, 3, 1}});
    });
    RunFrame(world, 1.f / 60);
    CHECK(box.get<Transform>().Position == glm::vec3(2, 3, 0));
    CHECK(std::abs(b2Body_GetMass(box.get<PhysicsBody2D>().Body) - 6.f) < .001f);
}

void PhysicsCircleMaterial() {
    flecs::world world;
    world.import<Physics2DModule>();
    auto entity = world.entity()
                      .set<PhysicsMaterial2D>({.Friction = .2f, .Restitution = .8f})
                      .set<CircleCollider2D>({.Radius = .5f, .Offset = {1, 2}})
                      .add<Transform>()
                      .set<RigidBody2D>({.Type = BodyType::DYNAMIC});
    const auto body = entity.get<PhysicsBody2D>().Body;
    const auto circle = entity.get<PhysicsBody2D>().Circle;
    CHECK(b2Shape_IsValid(circle));
    CHECK(b2Shape_GetFriction(circle) == .2f && b2Shape_GetRestitution(circle) == .8f);
    CHECK(std::abs(b2Body_GetMass(body) - .785398f) < .001f);
    entity.set<Transform>({.Scale = {2, -3, 1}});
    const auto geometry = b2Shape_GetCircle(circle);
    CHECK(geometry.radius == 1.5f && geometry.center.x == 2 && geometry.center.y == -6);
    entity.add<BoxCollider2D>();
    const auto box = entity.get<PhysicsBody2D>().Box;
    CHECK(b2Body_GetShapeCount(body) == 2);
    entity.set<PhysicsMaterial2D>({.Friction = .4f, .Restitution = .3f});
    for (auto shape : {circle, box}) {
        CHECK(b2Shape_GetFriction(shape) == .4f && b2Shape_GetRestitution(shape) == .3f);
    }
    entity.set<CircleCollider2D>({.IsTrigger = true});
    const auto trigger = entity.get<PhysicsBody2D>().Circle;
    CHECK(!b2Shape_IsValid(circle) && b2Shape_IsSensor(trigger));
    CHECK(b2Shape_GetRestitution(trigger) == .3f);
    entity.remove<PhysicsMaterial2D>();
    CHECK(b2Shape_GetFriction(box) == .6f && b2Shape_GetRestitution(trigger) == 0);
    entity.set<CircleCollider2D>({.Radius = 0});
    CHECK(!b2Shape_IsValid(trigger) && b2Shape_IsValid(box));
    entity.set<CircleCollider2D>({.Radius = 1});
    CHECK(b2Body_GetShapeCount(body) == 2);
    entity.remove<CircleCollider2D>();
    CHECK(b2Body_GetShapeCount(body) == 1 && b2Shape_IsValid(box));
    entity.add<CircleCollider2D>();
    const auto rebuilt = entity.get<PhysicsBody2D>().Circle;
    entity.destruct();
    CHECK(!b2Shape_IsValid(rebuilt) && !b2Shape_IsValid(box));
}

void PhysicsBounceAndFriction() {
    flecs::world world;
    world.import<Physics2DModule>();
    world.entity().add<Transform>().add<RigidBody2D>().set<BoxCollider2D>({.Size = {30, 1}});
    auto ball = [&](float x, float restitution) {
        return world.entity()
            .set<Transform>({.Position = {x, 4, 0}})
            .set<RigidBody2D>({.Type = BodyType::DYNAMIC})
            .add<CircleCollider2D>()
            .set<PhysicsMaterial2D>({.Restitution = restitution});
    };
    const auto soft = ball(-10, 0);
    const auto bouncy = ball(-7, .9f);
    auto slide = [&](float x, float friction) {
        auto box = world.entity()
                       .set<Transform>({.Position = {x, 1, 0}})
                       .set<RigidBody2D>({.Type = BodyType::DYNAMIC})
                       .add<BoxCollider2D>()
                       .set<PhysicsMaterial2D>({.Friction = friction});
        b2Body_SetLinearVelocity(box.get<PhysicsBody2D>().Body, {3, 0});
        return box;
    };
    const auto rough = slide(0, 1);
    const auto smooth = slide(5, 0);
    for (int i = 0; i < 75; ++i)
        RunFrame(world, 1.f / 60);
    CHECK(std::abs(soft.get<Transform>().Position.y - 1) < .02f);
    CHECK(bouncy.get<Transform>().Position.y > 3);
    CHECK(rough.get<Transform>().Position.x < 1);
    CHECK(smooth.get<Transform>().Position.x > 8);
}

void PhysicsMotion() {
    for (int fps : {30, 60, 120}) {
        flecs::world world;
        world.import<Physics2DModule>();
        auto box = world.entity()
                       .set<LinearVelocity2D>({{1, 0}})
                       .add<Transform>()
                       .set<RigidBody2D>({.Type = BodyType::DYNAMIC, .GravityScale = 0})
                       .set<BoxCollider2D>({.Size = {2, 1}})
                       .set<Force2D>({{4, 0}});
        // Two impulses on a 2 kg box add 3 m/s, independent of the number of steps.
        box.emit<ApplyImpulse2D>({{0, 2}});
        box.emit<ApplyImpulse2D>({{0, 4}});
        for (int i = 0; i < fps; ++i)
            RunFrame(world, 1.f / fps);
        const auto v = box.get<LinearVelocity2D>().Value;
        CHECK(glm::distance(v, glm::vec2(3, 3)) < .001f);
        CHECK(glm::distance(glm::vec2(box.get<Transform>().Position), glm::vec2(2, 3)) < .01f);

        box.remove<Force2D>();
        RunFrame(world, 1.f / 30);
        CHECK(box.get<LinearVelocity2D>().Value == v);
        box.set<LinearVelocity2D>({{-2, 1}});
        RunFrame(world, 1.f / 60);
        CHECK(box.get<LinearVelocity2D>().Value == glm::vec2(-2, 1));
    }

    flecs::world world;
    world.import<Physics2DModule>();
    for (auto type : {BodyType::STATIC, BodyType::KINEMATIC}) {
        auto box = world.entity()
                       .add<Transform>()
                       .set<RigidBody2D>({.Type = type})
                       .add<BoxCollider2D>()
                       .set<Force2D>({{10, 0}})
                       .set<LinearVelocity2D>({{2, 0}});
        box.emit<ApplyImpulse2D>({{1, 0}});
        RunFrame(world, 1.f / 60);
        CHECK(box.get<LinearVelocity2D>().Value == glm::vec2(0));
        CHECK(box.get<Transform>().Position == glm::vec3(0));
    }
}

void PhysicsCollisions() {
    flecs::world world;
    world.import<Physics2DModule>();
    auto floor = world.entity().add<Transform>().add<RigidBody2D>().add<BoxCollider2D>();
    auto ball = world.entity()
                    .set<Transform>({.Position = {0, .99f, 0}})
                    .set<RigidBody2D>({.Type = BodyType::DYNAMIC})
                    .set<CircleCollider2D>({.Radius = .5f});
    int enters = 0, exits = 0;
    for (auto self : {floor, ball}) {
        auto other = self == floor ? ball : floor;
        self.observe<CollisionEnter2D>([&, other](const CollisionEnter2D& hit) {
            CHECK(hit.Other == other);
            ++enters;
        });
        self.observe<CollisionExit2D>([&, other](const CollisionExit2D& hit) {
            CHECK(hit.Other == other);
            ++exits;
        });
    }
    for (int i = 0; i < 5; ++i)
        RunFrame(world, 1.f / 30);
    CHECK(enters == 2 && exits == 0);
    ball.set<LinearVelocity2D>({{0, 3}});
    RunFrame(world, 1.f / 15);
    CHECK(enters == 2 && exits == 2);
    for (int i = 0; i < 30; ++i)
        RunFrame(world, 1.f / 30);
    CHECK(enters == 4 && exits == 2);
    ball.destruct();
    RunFrame(world, 1.f / 30);
    CHECK(exits == 2);
}

void PhysicsTriggers() {
    for (bool visitor_is_trigger : {false, true}) {
        flecs::world world;
        world.import<Physics2DModule>();
        auto zone = world.entity()
                        .add<Transform>()
                        .add<RigidBody2D>()
                        .set<BoxCollider2D>({.IsTrigger = true});
        auto ball = world.entity()
                        .set<Transform>({.Position = {-2, 0, 0}})
                        .set<RigidBody2D>({.Type = BodyType::DYNAMIC, .GravityScale = 0})
                        .set<CircleCollider2D>({.Radius = .25f, .IsTrigger = visitor_is_trigger})
                        .set<LinearVelocity2D>({{4, 0}});
        int enters[2]{}, exits[2]{};
        for (int i = 0; i < 2; ++i) {
            auto self = i == 0 ? zone : ball;
            auto other = i == 0 ? ball : zone;
            self.observe<TriggerEnter2D>([&, i, other](const TriggerEnter2D& hit) {
                CHECK(hit.Other == other);
                ++enters[i];
            });
            self.observe<TriggerExit2D>([&, i, other](const TriggerExit2D& hit) {
                CHECK(hit.Other == other);
                ++exits[i];
            });
            self.observe<CollisionEnter2D>([](const CollisionEnter2D&) { CHECK(false); });
            self.observe<CollisionExit2D>([](const CollisionExit2D&) { CHECK(false); });
        }
        for (int i = 0; i < 15; ++i)
            RunFrame(world, 1.f / 30);
        CHECK(enters[0] == 1 && enters[1] == 1);
        CHECK(exits[0] == 0 && exits[1] == 0);
        for (int i = 0; i < 15; ++i)
            RunFrame(world, 1.f / 30);
        CHECK(enters[0] == 1 && enters[1] == 1);
        CHECK(exits[0] == 1 && exits[1] == 1);
        CHECK(std::abs(ball.get<Transform>().Position.x - 2.f) < .001f);
    }
}

void PhysicsFiltering() {
    constexpr std::uint64_t player = 1ULL << 63;
    constexpr std::uint64_t wall = 1ULL << 1;
    for (bool trigger : {false, true}) {
        flecs::world world;
        world.import<Physics2DModule>();
        auto zone = world.entity()
                        .add<Transform>()
                        .add<RigidBody2D>()
                        .set<BoxCollider2D>({.IsTrigger = trigger, .Filter = {wall, 0}});
        auto ball = world.entity()
                        .add<Transform>()
                        .set<RigidBody2D>({.Type = BodyType::DYNAMIC, .GravityScale = 0})
                        .set<CircleCollider2D>({.Filter = {player, wall}});
        int contacts = 0, overlaps = 0;
        ball.observe<CollisionEnter2D>([&](const CollisionEnter2D&) { ++contacts; });
        ball.observe<TriggerEnter2D>([&](const TriggerEnter2D&) { ++overlaps; });
        RunFrame(world, 1.f / 30);
        CHECK(contacts == 0 && overlaps == 0);
        CHECK(ball.get<Transform>().Position == glm::vec3(0));

        // Allow the player on the box, but exclude the wall on the ball.
        ball.get_mut<CircleCollider2D>().Filter.Mask = player;
        ball.modified<CircleCollider2D>();
        zone.get_mut<BoxCollider2D>().Filter.Mask = player;
        zone.modified<BoxCollider2D>();
        RunFrame(world, 1.f / 30);
        CHECK(contacts == 0 && overlaps == 0);

        ball.set<CircleCollider2D>({.Filter = {player, player | wall}});
        RunFrame(world, 1.f / 30);
        CHECK(contacts == (trigger ? 0 : 1));
        CHECK(overlaps == (trigger ? 1 : 0));
    }
}

void PhysicsRaycast() {
    flecs::world world;
    constexpr glm::vec2 from{1, 2}, to{11, 2};
    CHECK(!Raycast2D(world, from, to));
    world.import<Physics2DModule>();
    CHECK(!Raycast2D(world, from, to));
    auto wall = world.entity()
                    .set<Transform>({.Position = {8, 2, 0}})
                    .add<RigidBody2D>()
                    .set<BoxCollider2D>({.Size = {2, 2}});
    auto ring = world.entity()
                    .set<Transform>({.Position = {4, 2, 0}})
                    .add<RigidBody2D>()
                    .set<CircleCollider2D>({.Radius = 1, .IsTrigger = true, .Filter = {2, 1}});
    const auto near = Raycast2D(world, from, to);
    CHECK(near && near->Entity == ring);
    CHECK(glm::distance(near->Point, glm::vec2(3, 2)) < .001f);
    CHECK(glm::distance(near->Normal, glm::vec2(-1, 0)) < .001f);
    CHECK(std::abs(near->Distance - 2.f) < .001f);
    const auto far = Raycast2D(world, from, to, {.Mask = 1});
    CHECK(far && far->Entity == wall && std::abs(far->Distance - 6.f) < .001f);
    CHECK(!Raycast2D(world, from, to, {.Category = 4, .Mask = 2}));
    CHECK(!Raycast2D(world, from, from));
    CHECK(!Raycast2D(world, from, {2, 2}));
    const auto inside = Raycast2D(world, {4, 2}, to);
    CHECK(inside && inside->Entity == wall);
    ring.destruct();
    const auto remaining = Raycast2D(world, from, to);
    CHECK(remaining && remaining->Entity == wall);
}

void PhysicsShapeCasts() {
    flecs::world world;
    constexpr glm::vec2 from{1, 2}, to{11, 2};
    CHECK(!CircleCast2D(world, from, to, .5f));
    world.import<Physics2DModule>();
    auto wall = world.entity()
                    .set<Transform>({.Position = {8, 2, 0}})
                    .add<RigidBody2D>()
                    .set<BoxCollider2D>({.Size = {2, 2}});
    auto zone = world.entity()
                    .set<Transform>({.Position = {4, 2, 0}})
                    .add<RigidBody2D>()
                    .set<CircleCollider2D>({.Radius = 1, .IsTrigger = true, .Filter = {2, 1}});
    const auto circle = CircleCast2D(world, from, to, .5f);
    CHECK(circle && circle->Entity == zone);
    CHECK(std::abs(circle->Distance - 1.5f) < .01f);
    CHECK(glm::distance(circle->Point, glm::vec2(3, 2)) < .01f);
    CHECK(glm::distance(circle->Normal, glm::vec2(-1, 0)) < .01f);

    const auto box = BoxCast2D(world, from, to, {2, 1}, {.Mask = 1});
    CHECK(box && box->Entity == wall);
    CHECK(std::abs(box->Distance - 5.f) < .01f);
    CHECK(std::abs(box->Point.x - 7.f) < .01f);
    CHECK(!CircleCast2D(world, from, to, .5f, {.Category = 4, .Mask = 2}));
    CHECK(!BoxCast2D(world, from, from, {1, 1}));
    CHECK(!BoxCast2D(world, from, to, {0, 1}));
    CHECK(!CircleCast2D(world, from, to, -1));
    const auto inside = CircleCast2D(world, {4, 2}, to, .5f);
    CHECK(inside && inside->Entity == wall);

    // A sweep catches a ledge even when its center line misses.
    CHECK(!Raycast2D(world, {1, 3.25f}, {10, 3.25f}));
    const auto edge = BoxCast2D(world, {1, 3.25f}, {10, 3.25f}, {1, 1}, {.Mask = 1});
    CHECK(edge && edge->Entity == wall);
}

void PhysicsOverlaps() {
    flecs::world world;
    constexpr glm::vec2 center{10, 5};
    CHECK(OverlapCircle2D(world, center, 1).empty());
    world.import<Physics2DModule>();
    auto target = world.entity()
                      .set<Transform>({.Position = {center, 0}})
                      .add<RigidBody2D>()
                      .add<BoxCollider2D>()
                      .add<CircleCollider2D>();
    auto trigger = world.entity()
                       .set<Transform>({.Position = {11.25f, 5, 0}})
                       .add<RigidBody2D>()
                       .set<CircleCollider2D>({.Radius = .5f, .IsTrigger = true, .Filter = {2, 1}});
    const auto hits = OverlapCircle2D(world, center, 1);
    CHECK(hits.size() == 2);
    CHECK(std::ranges::count(hits, target) == 1);
    CHECK(std::ranges::count(hits, trigger) == 1);
    const auto solids = OverlapBox2D(world, center, {2, 1}, {.Mask = 1});
    CHECK(solids.size() == 1 && solids.front() == target);
    CHECK(OverlapCircle2D(world, center, 1, {.Category = 4, .Mask = 2}).empty());
    CHECK(OverlapBox2D(world, center, {1, 4}, {.Mask = 2}).empty());
    // The query bounds meet the circle's bounds at a corner, but the shapes miss.
    CHECK(OverlapCircle2D(world, {12, 5.75f}, .5f).empty());
    CHECK(OverlapBox2D(world, {12, 5.75f}, {.6f, .6f}).empty());
    CHECK(OverlapBox2D(world, center, {0, 1}).empty());
    CHECK(OverlapCircle2D(world, center, -1).empty());
    target.destruct();
    CHECK(OverlapBox2D(world, center, {2, 1}, {.Mask = 1}).empty());
}

void PhysicsDebugDrawing() {
    flecs::world world;
    const auto& scene = world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
    world.add<PhysicsDebugDraw2D>();
    RunFrame(world, 0);
    CHECK(scene.SpriteItems.empty());

    world.import<Physics2DModule>();
    world.entity().add<Transform>().add<RigidBody2D>().add<BoxCollider2D>();
    world.entity()
        .set<Transform>({.Position = {2, 1, 0}})
        .add<RigidBody2D>()
        .set<CircleCollider2D>({.Radius = .5f, .Offset = {1, 0}, .IsTrigger = true});
    RunFrame(world, 1.f / 60);
    CHECK(scene.SpriteItems.size() == 5);
    bool ring = false;
    for (const auto& item : scene.SpriteItems) {
        if (item.CircleInnerRadius) {
            CHECK(*item.CircleInnerRadius > 0);
            CHECK(glm::vec2(item.ModelToWorld[3]) == glm::vec2(3, 1));
            ring = true;
        }
    }
    CHECK(ring);

    world.entity()
        .set<Transform>({.Position = {0, .99f, 0}})
        .set<RigidBody2D>({.Type = BodyType::DYNAMIC})
        .add<CircleCollider2D>();
    RunFrame(world, 1.f / 60);
    // Four edges, two rings, a contact point and its normal.
    CHECK(scene.SpriteItems.size() == 8);
    world.remove<PhysicsDebugDraw2D>();
    RunFrame(world, 1.f / 60);
    CHECK(scene.SpriteItems.empty());
}

void AnimationEasing() {
    for (auto curve : {Easing::LINEAR, Easing::IN_QUAD, Easing::OUT_QUAD, Easing::IN_OUT_QUAD,
                       Easing::IN_CUBIC, Easing::OUT_CUBIC, Easing::IN_OUT_CUBIC, Easing::IN_SINE,
                       Easing::OUT_SINE, Easing::IN_OUT_SINE, Easing::SMOOTHSTEP}) {
        CHECK(Ease(-1, curve) == 0 && Ease(0, curve) == 0);
        CHECK(Ease(1, curve) == 1 && Ease(2, curve) == 1);
        CHECK(Ease(.25f, curve) < Ease(.5f, curve));
        CHECK(Ease(.5f, curve) < Ease(.75f, curve));
    }
    CHECK(Ease(.25f, Easing::IN_OUT_QUAD) == .125f);
    CHECK(Ease(.75f, Easing::IN_OUT_CUBIC) == .9375f);
    CHECK(Ease(.25f, Easing::SMOOTHSTEP) == .15625f);
    CHECK(std::abs(Ease(.5f, Easing::IN_OUT_SINE) - .5f) < 1e-6f);

    const AnimationTrack<float> jump("Position.y", {{1, 0, Interpolation::LINEAR, Easing::OUT_QUAD},
                                                    {3, 8, Interpolation::LINEAR, Easing::IN_QUAD},
                                                    {4, 0, Interpolation::STEP, Easing::OUT_SINE},
                                                    {5, 1}});
    CHECK(jump.Sample(2) == 6 && jump.Sample(3) == 8 && jump.Sample(3.5) == 6);
    CHECK(jump.Sample(4.9) == 0 && jump.Sample(5) == 1);
    const AnimationTrack<glm::vec4> fade(
        "Color", {{0, glm::vec4(1), Interpolation::LINEAR, Easing::OUT_CUBIC}, {1, glm::vec4(0)}});
    CHECK(fade.Sample(.5) == glm::vec4(.125f));
    const glm::vec3 axis{0, 0, 1};
    const AnimationTrack<glm::quat> turn(
        "Rotation", {{0, glm::quat(1, 0, 0, 0), Interpolation::LINEAR, Easing::IN_CUBIC},
                     {1, -glm::angleAxis(2.f, axis)}});
    CHECK(glm::dot(turn.Sample(.5), glm::angleAxis(.25f, axis)) > .99999f);
}

void AnimationSampling() {
    const AnimationTrack<glm::vec3> position("Body/Transform.Position",
                                             {{0.5, glm::vec3(0)}, {1.5, glm::vec3(10)}});
    const AnimationTrack<glm::vec4> color("SpriteRenderer.Color",
                                          {{0.0, glm::vec4(1)}, {1.0, glm::vec4(0)}});
    const AnimationClip clip({position, color});
    CHECK(clip.Duration == 1.5);
    CHECK(std::get<AnimationTrack<glm::vec3>>(clip.Tracks.front()).GetPath() ==
          "Body/Transform.Position");
    CHECK(position.Sample(0.0) == glm::vec3(0));
    CHECK(position.Sample(1.0) == glm::vec3(5));
    CHECK(color.Sample(0.25).a == 0.75f);
    CHECK(color.Sample(clip.Duration) == glm::vec4(0));

    const AnimationTrack<float> opacity(
        "SpriteRenderer.Color.w", {{0.0, 0.0f, Interpolation::STEP}, {0.5, 1.0f}, {1.0, 0.0f}});
    CHECK(opacity.Sample(0.49) == 0.0f);
    CHECK(opacity.Sample(0.5) == 1.0f);
    CHECK(opacity.Sample(0.75) == 0.5f);

    const glm::vec3 axis(0, 0, 1);
    const AnimationTrack<glm::quat> rotation(
        "Transform.Rotation", {{0.0, glm::quat(1, 0, 0, 0)}, {1.0, -glm::angleAxis(2.0f, axis)}});
    CHECK(glm::dot(rotation.Sample(0.25), glm::angleAxis(0.5f, axis)) > 0.99999f);

    const AnimationTrack<glm::vec2> pivot("SpriteRenderer.Pivot", {{0.0, glm::vec2(0.5f)}});
    CHECK(pivot.Sample(1.0) == glm::vec2(0.5f));

    try {
        AnimationTrack<float>("Value", {{0.0, 1.0f}, {0.0, 2.0f}});
        CHECK(false);
    } catch (const log::FatalError&) {
    }
}

void AnimationPlayback() {
    const AnimationClip jump(
        {AnimationTrack<float>("Transform.Position.y", {{0.0, 0.0f}, {0.5, 10.0f}, {1.0, 0.0f}})});
    const AnimationClip idle({AnimationTrack<float>("Transform.Position.y", {{0.0, 0.0f}})});
    AnimationLibrary library;
    library.AddClip("Jump", jump);
    library.AddClip("Idle", idle);

    flecs::world world;
    auto first = world.entity().emplace<AnimationPlayer>(library);
    auto second = world.entity().emplace<AnimationPlayer>(library);
    auto& a = first.get_mut<AnimationPlayer>();
    auto& b = second.get_mut<AnimationPlayer>();
    CHECK(!a.IsPlaying() && !a.GetCurrentClip());
    a.Play("Jump");
    b.Play("Jump", true);
    CHECK(a.GetCurrentClip() == &jump && b.GetCurrentClip() == &jump);
    a.SetSpeed(2.0f);
    a.Advance(0.25);
    b.Advance(2.25);
    CHECK(a.GetTime() == 0.5 && b.GetTime() == 0.25);
    a.Pause();
    a.Advance(1.0);
    CHECK(a.GetTime() == 0.5);
    a.Seek(0.75);
    CHECK(!a.IsPlaying() && a.GetTime() == 0.75);
    a.Resume();
    a.Advance(0.25);
    CHECK(!a.IsPlaying() && a.GetTime() == 1.0);
    a.Play("Jump");
    CHECK(a.IsPlaying() && a.GetTime() == 0.0);
    b.Seek(-1.0);
    CHECK(b.GetTime() == 0.0);
    b.Seek(2.0);
    CHECK(b.GetTime() == 1.0);
    b.Stop();
    b.Resume();
    CHECK(!b.IsPlaying() && b.GetTime() == 0.0);
    b.Play("Idle", true);
    b.Advance(0.1);
    CHECK(b.GetCurrentClip() == &idle && !b.IsPlaying() && b.GetTime() == 0.0);
}

void SceneStackLayout() {
    flecs::world world;
    world.entity().set<Camera2D>({{10, 10}});
    auto stack = world.entity()
                     .set<Control>({.AnchorMax = {0, 0}, .OffsetMin = {10, 20}, .OffsetMax = {54, 64}})
                     .set<StackLayout>({LayoutDirection::VERTICAL, 4, 2});
    auto first = AddChild(stack).add<Control>().set<Rectangle2D>({.Size = {1, 1}});
    auto second = AddChild(stack).set<Control>({.MarginBefore = 6}).set<Rectangle2D>({.Size = {2, 2}});
    UILayoutSystem::Arrange(world, {100, 100});
    CHECK(first.get<Control>().Position == glm::vec2(12, 22));
    CHECK(first.get<Control>().Size == glm::vec2(40, 10));
    CHECK(second.get<Control>().Position == glm::vec2(12, 42));
    CHECK(second.get<Control>().Size == glm::vec2(40, 20));

    stack.get_mut<StackLayout>().Direction = LayoutDirection::HORIZONTAL;
    stack.get_mut<Control>().OffsetMax.x -= 18;
    UILayoutSystem::Arrange(world, {100, 100});
    CHECK(first.get<Control>().Size == glm::vec2(5, 40));
    CHECK(second.get<Control>().Position == glm::vec2(24, 22));
    CHECK(second.get<Control>().Size == glm::vec2(10, 40));
    CHECK(second.get<Control>().MarginBefore == 6);
}

void ButtonRendering() {
    flecs::world world;
    const auto& scene = world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
    Rectangle2D rect;
    rect.BorderWidth = .05f;
    ButtonStyle style;
    style.PressedBorderColor = glm::vec4(.3f);
    auto entity = world.entity().add<Transform>().set(rect).add<Button>().set(style);
    auto& button = entity.get_mut<Button>();
    auto check = [&](glm::vec4 color, glm::vec4 border) {
        RunFrame(world, 0);
        CHECK(scene.SpriteItems.size() == 1);
        CHECK(scene.SpriteItems.front().Color == color);
        CHECK(scene.SpriteItems.front().Effect.ExtraParameters == border);
        CHECK(entity.get<Rectangle2D>().Color == rect.Color);
    };
    check(rect.Color, rect.BorderColor);
    button.Hovered = true;
    check(style.HoverColor, style.HoverBorderColor);
    button.Down = true;
    check(style.PressedColor, style.PressedBorderColor);
    button.Hovered = false;
    check(rect.Color, rect.BorderColor);
    button.Hovered = button.Disabled = true;
    check(style.DisabledColor, style.DisabledBorderColor);

    entity.set<ButtonMotion>({.HoverY = .25f, .PressedY = -.25f, .Speed = 1, .PressedSpeed = 2});
    entity.get_mut<Button>().Disabled = entity.get_mut<Button>().Down = false;
    RunFrame(world, .125f);
    CHECK(scene.SpriteItems.size() == 1);
    CHECK(scene.SpriteItems[0].ModelToWorld[3].y == .125f);
    CHECK(entity.get<Transform>().WorldMatrix[3].y == 0);
    entity.get_mut<Button>().Down = true;
    RunFrame(world, .125f);
    CHECK(scene.SpriteItems[0].ModelToWorld[3].y == -.125f);
    RunFrame(world, 1);
    CHECK(scene.SpriteItems[0].ModelToWorld[3].y == -.25f);
    entity.get_mut<Button>().Hovered = false;
    RunFrame(world, 1);
    CHECK(scene.SpriteItems[0].ModelToWorld[3].y == 0);
}

void CanvasButtons() {
    Canvas2D canvas({100, 80});
    canvas.Begin({100, 80});
    flecs::world world;
    world.emplace<UIResources>(canvas);
    world.import<UIModule>();
    Sprite icon;
    auto entity =
        world.entity()
            .set<Control>({.AnchorMax = {0, 0}, .OffsetMin = {10, 20}, .OffsetMax = {90, 40}})
            .add<Button>()
            .set<Rectangle2D>({.Size = {4, 1}})
            .set<ButtonStyle>({.UseHoverTextColor = true, .HoverTextColor = glm::vec4(.6f)})
            .set<ButtonMotion>({.HoverY = .1f})
            .set<Text2D>({.Text = "Play", .FontPath = "menu.ttf"});
    world.entity().child_of(entity).set<Offset2D>({{0, .05f}}).set<Rectangle2D>({.Size = {4, 1}});
    world.entity().child_of(entity).set<Offset2D>({{-1.4f, 0}})
        .set<Sprite2D>({"chat.png", {.4f, .4f}}).set(icon);
    entity.get_mut<Button>().Hovered = true;
    RunFrame(world, .2f);
    const auto& items = canvas.GetScene().SpriteItems;
    CHECK(items.empty());
    int resolved = 0;
    auto resolve = [&](const Text2D& text, float size) {
        ++resolved;
        CHECK(size == 5 && text.Color == glm::vec4(.6f));
        return Label{};
    };
    const flecs::entity buttons[]{entity};
    const auto& renderer = world.get<UIRenderSystem>();
    renderer.DrawButtons(buttons, 20, resolve);
    CHECK(resolved == 1 && items.size() == 3);
    CHECK(items[0].ModelToWorld[3].y == -29);
    CHECK(items[1].ModelToWorld[3] == glm::vec4(50, -28, 0, 1));
    CHECK(items[1].Color == entity.get<ButtonStyle>().HoverColor);
    CHECK(items[2].ModelToWorld[3] == glm::vec4(22, -28, 0, 1));
    CHECK(entity.get<Control>().Position == glm::vec2(10, 20));
    CHECK(entity.get<Text2D>().Color == glm::vec4(1));
    auto group = world.entity().set<SceneIdentity>({"status", "Status", false});
    entity.child_of(group);
    renderer.DrawButtons(buttons, 20, resolve);
    CHECK(resolved == 1 && items.size() == 3);
    group.get_mut<SceneIdentity>().Visible = true;
    entity.get_mut<Control>().Size = {};
    renderer.DrawButtons(buttons, 20, resolve);
    CHECK(resolved == 1 && items.size() == 3);
}

void RectangleRendering() {
    flecs::world world;
    const auto& scene = world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
    auto panel = world.entity().add<Transform>().set<Rectangle2D>(
        {{4, 2}, glm::vec4(.75f), .5f, .125f, glm::vec4(.25f)});
    RunFrame(world, 0);
    CHECK(scene.SpriteItems.size() == 1);
    const auto& item = scene.SpriteItems.front();
    CHECK(item.Size == glm::vec2(4, 2) && item.Color == glm::vec4(.75f));
    CHECK(item.Effect.Rectangle && item.Effect.Parameters == glm::vec3(2, .25f, .0625f));
    CHECK(item.Effect.ExtraParameters == glm::vec4(.25f));

    Canvas2D canvas({100, 100});
    auto rect = panel.get<Rectangle2D>();
    rect.CornerRadius = rect.BorderWidth = 10;
    canvas.DrawRectangle(rect, glm::mat4(1));
    rect.CornerRadius = rect.BorderWidth = 0;
    canvas.DrawRectangle(rect, glm::mat4(1));
    rect.Size.x = 0;
    canvas.DrawRectangle(rect, glm::mat4(1));
    const auto& items = canvas.GetScene().SpriteItems;
    CHECK(items.size() == 2 && items[0].Effect.Parameters == glm::vec3(2, .5f, .5f));
    CHECK(!items[1].Effect.Rectangle);
}

void CircleRendering() {
    flecs::world world;
    const auto& scene = world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
    auto circle = world.entity()
                      .set<Transform>({.Position = {2, 3, 0}, .Scale = {2, 1, 1}})
                      .set<Circle2D>({2, .5f, glm::vec4(.75f)});
    RunFrame(world, 0);
    CHECK(scene.SpriteItems.size() == 1);
    const auto& item = scene.SpriteItems.front();
    CHECK(item.Size == glm::vec2(4) && item.Color == glm::vec4(.75f));
    CHECK(item.ModelToWorld[0].x == 2 && item.ModelToWorld[3] == glm::vec4(2, 3, 0, 1));
    CHECK(item.CircleInnerRadius == .75f);
    circle.get_mut<Circle2D>().Radius = 0;
    RunFrame(world, 0);
    CHECK(scene.SpriteItems.empty());

    Canvas2D canvas({100, 100});
    canvas.DrawCircle({5, 6}, 1, glm::vec4(1));
    canvas.DrawCircle({5, 6}, 1, glm::vec4(1), 3);
    canvas.DrawCircle({5, 6}, 1, glm::vec4(1), -1);
    const auto& items = canvas.GetScene().SpriteItems;
    CHECK(items.size() == 2 && items[0].CircleInnerRadius == 0 && items[1].CircleInnerRadius == 0);
    CHECK(items[0].ModelToWorld[3] == glm::vec4(5, -6, 0, 1));
}

void LineRendering() {
    flecs::world world;
    const auto& scene = world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
    auto line = world.entity().set<Transform>({.Position = {2, 3, 0}, .Scale = {2, 1, 1}})
                    .set<Line2D>({{0, 0}, {3, 4}, .25f, glm::vec4(.5f)});
    RunFrame(world, 0);
    CHECK(scene.SpriteItems.size() == 1);
    const auto& item = scene.SpriteItems.front();
    CHECK(item.Size == glm::vec2(5, .25f) && item.Color == glm::vec4(.5f));
    CHECK(item.ModelToWorld * glm::vec4(-2.5f, 0, 0, 1) == glm::vec4(2, 3, 0, 1));
    CHECK(item.ModelToWorld * glm::vec4(2.5f, 0, 0, 1) == glm::vec4(8, 7, 0, 1));
    line.get_mut<Line2D>().To = {};
    RunFrame(world, 0);
    CHECK(scene.SpriteItems.empty());

    Canvas2D canvas({100, 100});
    canvas.DrawLine({1, 2}, {1, 6}, glm::vec4(1), 0);
    canvas.DrawLine({1, 2}, {1, 6}, glm::vec4(1));
    CHECK(canvas.GetScene().SpriteItems.size() == 1);
    CHECK(canvas.GetScene().SpriteItems.front().ModelToWorld[3] == glm::vec4(1, -4, 0, 1));
}

void AnimationEvents() {
    const AnimationClip clip({AnimationTrack<float>("Transform.Position.x", {{0, 0}, {1, 1}})},
                             {{0, "PlayAudio", ""}, {.5, "PauseAudio", "Body/Speaker"},
                              {.5, "PlayAudio", "Body/Speaker"}, {1, "StopAudio", ""}});
    AnimationLibrary library;
    library.AddClip("test", clip);
    std::string events;
    flecs::world world;
    world.import<TransformModule>();
    world.import<AnimationModule>();
    auto root = world.entity().add<Transform>().emplace<AnimationPlayer>(library);
    auto body = AddChild(root).set_name("Body");
    auto speaker = AddChild(body).set_name("Speaker");
    root.observe<PlayAudio>([&] { events += 'A'; });
    speaker.observe<PauseAudio>([&] { events += 'B'; });
    speaker.observe<PlayAudio>([&] { events += 'C'; });
    root.observe<StopAudio>([&] { events += 'D'; });

    auto& player = root.get_mut<AnimationPlayer>();
    player.Play("test");
    RunFrame(world, .5f);
    CHECK(events == "ABC");
    player.Pause();
    RunFrame(world, 1);
    player.Seek(.25);
    RunFrame(world, 0);
    CHECK(events == "ABC");
    player.Resume();
    RunFrame(world, 1);
    RunFrame(world, 1);
    CHECK(events == "ABCBCD");

    events.clear();
    player.Play("test", true);
    player.SetSpeed(2);
    RunFrame(world, 1);
    CHECK(events == "ABCDABCDA");
    player.Seek(1);
    RunFrame(world, 0);
    CHECK(events == "ABCDABCDA");
    player.Seek(.75);
    RunFrame(world, .0625f);
    CHECK(events == "ABCDABCDA");
    player.Stop();
    RunFrame(world, 1);
    CHECK(events == "ABCDABCDA");
}

void ParticleEvents() {
    const AnimationClip clip({AnimationTrack<float>("Transform.Position.x", {{0, 0}, {1, 80}})},
                             {{.25, "EmitParticles", "Dust"},
                              {.5, "EmitParticles", "Dust"}});
    AnimationLibrary library;
    library.AddClip("move", clip);
    Canvas2D canvas({100, 100});
    flecs::world world;
    world.emplace<ParticleModule::Resources>(canvas);
    world.import<ParticleModule>();
    world.import<AnimationModule>();
    auto root = world.entity().add<Transform>().emplace<AnimationPlayer>(library);
    auto dust = AddChild(root).set_name("Dust").set<Transform>({.Position = {3, 10, 0}});
    ParticleEmitter2D emitter;
    emitter.Particle.Count = 2;
    emitter.Particle.Duration = .5f;
    emitter.Particle.MinVelocity = emitter.Particle.MaxVelocity = 0;
    emitter.Particle.Gravity = {};
    dust.set<ParticleEmitter2D>(emitter);
    auto frame = [&](float delta) {
        canvas.Begin({100, 100});
        RunFrame(world, delta);
        return canvas.GetScene().SpriteItems.size();
    };
    root.get_mut<AnimationPlayer>().Play("move");
    CHECK(frame(.125f) == 0);
    CHECK(frame(.375f) == 4);
    CHECK(canvas.GetScene().SpriteItems.front().ModelToWorld[3] == glm::vec4(43, -10, 0, 1));
    dust.emit<EmitParticles>();
    CHECK(frame(.25f) == 6);
    CHECK(canvas.GetScene().SpriteItems.front().ModelToWorld[3] == glm::vec4(43, -10, 0, 1));
    CHECK(canvas.GetScene().SpriteItems.back().ModelToWorld[3] == glm::vec4(63, -10, 0, 1));
    dust.emit<EmitParticles>();
    dust.destruct();
    CHECK(frame(.25f) == 2);
    CHECK(frame(.25f) == 0);
}

void PropertyAnimation() {
    const AnimationClip jump({
        AnimationTrack<float>("Transform.Position.x", {{0, 0}, {1, 4}}),
        AnimationTrack<glm::vec3>("Body/Transform.Position", {{0, {0, 0, 0}}, {1, {0, 8, 0}}}),
        AnimationTrack<glm::vec4>("Body/Icon/SpriteRenderer.Color",
                                  {{0, glm::vec4(1)}, {1, glm::vec4(0)}}),
    });
    const AnimationClip invalid({AnimationTrack<float>("Transform.Scale", {{0, 2}})});
    AnimationLibrary library;
    library.AddClip("Jump", jump);
    library.AddClip("Invalid", invalid);

    flecs::world world;
    world.import<AnimationModule>();
    const auto& scene = world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
    auto root = world.entity().add<Transform>().emplace<AnimationPlayer>(library);
    auto body = AddChild(root).set_name("Body").add<Transform>();
    auto icon = AddChild(body).set_name("Icon").add<Transform>().add<SpriteRenderer>();
    auto& player = root.get_mut<AnimationPlayer>();
    player.Play("Jump");
    RunFrame(world, 0.25f);
    CHECK(scene.SpriteItems.size() == 1);
    CHECK(scene.SpriteItems.front().ModelToWorld[3] == glm::vec4(1, 2, 0, 1));
    CHECK(scene.SpriteItems.front().Color == glm::vec4(0.75f));

    icon.emplace<Health>(10);
    player.Pause();
    player.Seek(0.75);
    RunFrame(world, 0.25f);
    CHECK(icon.get<SpriteRenderer>().Color == glm::vec4(0.25f));
    player.Resume();
    RunFrame(world, 0.25f);
    CHECK(!player.IsPlaying());
    CHECK(body.get<Transform>().Position.y == 8.0f);
    player.Stop();
    RunFrame(world, 0);
    CHECK(body.get<Transform>().Position.y == 0.0f);
    player.Play("Invalid");
    try {
        RunFrame(world, 0);
        CHECK(false);
    } catch (const log::FatalError&) {
        CHECK(root.get<Transform>().Scale == glm::vec3(1));
    }
}

void ComponentReflection() {
    flecs::world world;
    world.import<RenderModule>();
    auto entity = world.entity().add<Transform>().add<SpriteRenderer>();

    glm::vec2 pose{};
    auto motion = world.cursor<glm::vec2>(&pose);
    CHECK(motion.push() == 0);
    CHECK(motion.member("y") == 0);
    CHECK(motion.set_float(0.5) == 0);
    CHECK(motion.pop() == 0);
    CHECK(pose == glm::vec2(0.0f, 0.5f));

    auto transform = world.cursor<Transform>(&entity.get_mut<Transform>());
    CHECK(transform.push() == 0);
    CHECK(transform.member("Position") == 0);
    CHECK(transform.push() == 0);
    CHECK(transform.member("x") == 0);
    CHECK(transform.set_float(10.0) == 0);
    CHECK(transform.pop() == 0);
    CHECK(transform.member("Rotation") == 0);
    CHECK(transform.push() == 0);
    CHECK(transform.member("w") == 0);
    CHECK(transform.get_float() == 1.0);
    CHECK(transform.pop() == 0);
    CHECK(transform.member("Scale") == 0);
    CHECK(transform.get_ptr() == &entity.get<Transform>().Scale);
    CHECK(transform.pop() == 0);
    entity.modified<Transform>();
    CHECK(entity.get<Transform>().Position.x == 10.0f);

    auto sprite = world.cursor<SpriteRenderer>(&entity.get_mut<SpriteRenderer>());
    CHECK(sprite.push() == 0);
    CHECK(sprite.member("Color") == 0);
    CHECK(sprite.push() == 0);
    CHECK(sprite.member("w") == 0);
    CHECK(sprite.set_float(0.25) == 0);
    CHECK(sprite.pop() == 0);
    CHECK(sprite.pop() == 0);
    entity.modified<SpriteRenderer>();
    CHECK(entity.get<SpriteRenderer>().Color.a == 0.25f);
}

void ComponentsAndQueries() {
    flecs::world world;
    auto player = world.entity();
    auto copy = player;
    player.emplace<Health>(10);
    player.add<Transform>();
    world.entity().emplace<Health>(20);
    world.entity().add<Transform>();

    int matches = 0;
    world.query_builder<Health, const Transform>().each([&](Health& health, const Transform&) {
        ++matches;
        health.Value -= 3;
    });
    CHECK(matches == 1);
    const flecs::world& read_only = world;
    read_only.query_builder<const Health, const Transform>().each(
        [&](flecs::entity handle, auto& health, const Transform&) {
            static_assert(std::is_const_v<std::remove_reference_t<decltype(health)>>);
            CHECK(handle == player);
            CHECK(health.Value == 7);
            ++matches;
        });
    CHECK(matches == 2);
    CHECK(copy.get<Health>().Value == 7);
    player.remove<Health>();
    CHECK(!player.has<Health>());
    player.remove<Health>();
    CHECK(!player.has<Health>());
    CHECK(slop::DestroyEntity(world, player));
    CHECK(world.entity().is_alive());
    CHECK(!copy.is_alive());
    CHECK(!slop::DestroyEntity(world, copy));
}

struct Selected {};

void TagsAndSceneEntities() {
    flecs::world world;
    auto root = world.entity();
    auto child = slop::AddChild(root);
    auto empty = world.entity();
    root.emplace<Health>(1);
    child.emplace<Health>(2);
    child.add<Selected>();
    int count = 0;
    struct SceneNode {};
    root.add<SceneNode>();
    child.add<SceneNode>();
    empty.add<SceneNode>();
    world.query_builder<>()
        .with<SceneNode>()
        .without(flecs::ChildOf, flecs::Wildcard)
        .each([&](flecs::entity e) {
            CHECK(e == root || e == empty);
            ++count;
        });
    CHECK(count == 2);
    CHECK(child.has<Selected>());
    child.remove<Selected>();
    CHECK(!child.has<Selected>());
    CHECK(child.parent() == root);
    CHECK(child.get<Health>().Value == 2);
}

void Hierarchy() {
    flecs::world world, other;
    auto root = world.entity();
    auto a = slop::AddChild(root);
    auto b = slop::AddChild(root);
    auto leaf = slop::AddChild(a);
    CHECK(!slop::SetParent(root, leaf));
    CHECK(!slop::SetParent(a, a));
    CHECK(!slop::SetParent(a, other.entity()));
    CHECK(!slop::DestroyEntity(other, a));
    CHECK(slop::SetParent(a, root));
    CHECK(slop::GetChildren(root).size() == 2);
    CHECK(slop::GetChildren(root)[0] == a);
    CHECK(slop::SetParent(a, b));
    CHECK(a.parent() == b);
    CHECK(slop::GetChildren(root).size() == 1);
    CHECK(slop::SetParent(a, root));
    CHECK(slop::GetChildren(b).empty());
    CHECK(slop::GetChildren(root).size() == 2);
    CHECK(slop::GetChildren(root)[0] == b && slop::GetChildren(root)[1] == a);
    CHECK(slop::DestroyEntity(world, root));
    CHECK(a.is_alive() && !a.parent());
    CHECK(b.is_alive() && !b.parent());
    CHECK(leaf.parent() == a);
}

void OrderedChildrenAndDeletion() {
    flecs::world world;
    auto root = world.entity();
    auto first = slop::AddChild(root);
    auto middle = slop::AddChild(root);
    auto last = slop::AddChild(root);
    auto child = slop::AddChild(middle);
    auto leaf = slop::AddChild(child);
    child.ensure<Transform>().Position.x = 3;
    first.emplace<Health>(1);
    last.add<Selected>();
    first.remove<Health>();
    CHECK(!first.has<Health>());
    CHECK(slop::GetChildren(root).size() == 3);
    CHECK(slop::GetChildren(root)[0] == first);
    CHECK(slop::GetChildren(root)[1] == middle);
    CHECK(slop::GetChildren(root)[2] == last);

    CHECK(slop::DestroyEntity(world, middle));
    CHECK(!middle.is_alive() && slop::GetChildren(middle).empty());
    CHECK(slop::GetChildren(root).size() == 2);
    CHECK(slop::GetChildren(root)[0] == first && slop::GetChildren(root)[1] == last);
    CHECK(child.is_alive() && !child.parent());
    CHECK(child.get<Transform>().Position.x == 3);
    CHECK(leaf.parent() == child);
    CHECK(slop::SetParent(child, root));
    CHECK(slop::GetChildren(root).back() == child);
}

void CheckMatrix(const glm::mat4& actual, const glm::mat4& expected) {
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            CHECK(std::abs(actual[col][row] - expected[col][row]) < 1e-5f);
        }
    }
}

void Physics3DCapsule() {
    flecs::world world;
    world.import<TransformModule>();
    auto body = world.entity()
                    .set<Transform>({.Scale = {1, 2, 3}})
                    .add<RigidBody3D>()
                    .set<CapsuleCollider3D>({.Radius = .25f,
                                             .CylinderHeight = 2,
                                             .Offset = {0, 1, 0},
                                             .IsTrigger = true,
                                             .Filter = {2, 1}});
    const auto preview = GetDebugCollider3D(body);
    CHECK(preview && preview->Shape == ColliderShape3D::CAPSULE && preview->Trigger);
    CheckMatrix(preview->Model,
                Transform{.Position = {0, 2, 0}, .Scale = {.75f, 2.75f, .75f}}.GetMatrix());
    world.import<Physics3DModule>();
    CheckMatrix(GetDebugCollider3D(body).value().Model, preview->Model);
    const auto cap = Raycast3D(world, {0, 8, 0}, {0, 2, 0});
    CHECK(cap && cap->Entity == body && std::abs(cap->Point.y - 4.75f) < .001f);
    CHECK(OverlapSphere3D(world, {0, 2, 0}, .1f, {.Mask = 1}).empty());
    CHECK(OverlapSphere3D(world, {.7f, 2, 0}, .1f).size() == 1);
    CHECK(OverlapSphere3D(world, {.7f, 4.7f, 0}, .1f).empty());

    body.add<BoxCollider3D>();
    CHECK(!body.has<PhysicsBody3D>());
    body.remove<BoxCollider3D>();
    CHECK(GetDebugCollider3D(body));
    body.set<CapsuleCollider3D>({.CylinderHeight = 0});
    CHECK(!GetDebugCollider3D(body));
    body.set<CapsuleCollider3D>({});
    body.set<Transform>({.Position = {0, 3, 0}});
    body.set<RigidBody3D>({.Type = BodyType::DYNAMIC});
    world.entity()
        .set<Transform>({.Position = {0, -.5f, 0}})
        .add<RigidBody3D>()
        .add<BoxCollider3D>();
    for (int i = 0; i < 90; ++i)
        RunFrame(world, 1.f / 60);
    CHECK(std::abs(body.get<Transform>().Position.y - 1.f) < .03f);
}

void Physics3DColliderPreview() {
    flecs::world world;
    world.import<TransformModule>();
    auto parent = world.entity().set<Transform>(
        {.Position = {4, 5, 6}, .Rotation = glm::angleAxis(.7f, glm::vec3{0, 0, 1})});
    auto box = AddChild(parent)
                   .set<Transform>({.Scale = {-2, 3, 4}})
                   .add<RigidBody3D>()
                   .set<BoxCollider3D>({.Size = {1, 2, 3}, .Offset = {1, 0, 0}, .IsTrigger = true});
    auto ball = world.entity()
                    .set<Transform>({.Position = {10, 0, 0}, .Scale = {1, 2, 3}})
                    .set<RigidBody3D>({.Type = BodyType::DYNAMIC})
                    .set<SphereCollider3D>({.Radius = .25f, .Offset = {0, 1, 0}});
    const auto box_preview = GetDebugCollider3D(box);
    const auto ball_preview = GetDebugCollider3D(ball);
    CHECK(box_preview && box_preview->Shape == ColliderShape3D::BOX && box_preview->Trigger);
    CHECK(ball_preview && ball_preview->Shape == ColliderShape3D::SPHERE && !ball_preview->Trigger);
    CheckMatrix(box_preview->Model,
                parent.get<Transform>().GetMatrix() *
                    Transform{.Position = {-2, 0, 0}, .Scale = {1, 3, 6}}.GetMatrix());
    CheckMatrix(ball_preview->Model,
                Transform{.Position = {10, 2, 0}, .Scale = glm::vec3{.75f}}.GetMatrix());

    world.import<Physics3DModule>();
    CheckMatrix(GetDebugCollider3D(box).value().Model, box_preview->Model);
    CheckMatrix(GetDebugCollider3D(ball).value().Model, ball_preview->Model);
    RunFrame(world, 1.f / 30);
    CHECK(GetDebugCollider3D(ball).value().Model[3].y < 2.f);
    ball.set<SphereCollider3D>({.Radius = 0});
    CHECK(!GetDebugCollider3D(ball));
    box.add<SphereCollider3D>();
    CHECK(!GetDebugCollider3D(box));
}

void TransformHierarchy() {
    flecs::world world;
    world.import<TransformModule>();
    auto root = world.entity();
    auto& base = root.ensure<Transform>();
    base.Position.x = 5;
    base.Scale = glm::vec3{2};
    base.Rotation = glm::angleAxis(0.5f, glm::vec3{0, 0, 1});
    const auto parent_matrix = base.GetMatrix();
    auto group = slop::AddChild(root); // No transform on this intermediate node.
    auto child = world.entity();
    child.ensure<Transform>().Position.y = 3;
    const auto local = child.get<Transform>().GetMatrix();
    CHECK(slop::SetParent(child, group, ParentMode::KEEP_LOCAL));
    slop::RunFrame(world, 0);
    CheckMatrix(child.get<Transform>().GetMatrix(), local);
    CheckMatrix(child.get<Transform>().WorldMatrix, parent_matrix * local);

    // Reparenting must see edits made since the last update.
    root.get_mut<Transform>().Position.x = 9;
    const auto expected = root.get<Transform>().GetMatrix() * local;
    auto target = world.entity();
    target.ensure<Transform>().Position.z = 7;
    CHECK(slop::SetParent(child, target, ParentMode::KEEP_WORLD));
    slop::RunFrame(world, 0);
    CheckMatrix(child.get<Transform>().WorldMatrix, expected);
    CHECK(slop::RemoveParent(child, ParentMode::KEEP_WORLD));
    CheckMatrix(child.get<Transform>().GetMatrix(), expected);
    target.get_mut<Transform>().Scale.x = 0;
    CHECK(!slop::SetParent(child, target, ParentMode::KEEP_WORLD));
    CHECK(!child.parent());
    CheckMatrix(child.get<Transform>().GetMatrix(), expected);
}

void RegisterTrace(flecs::world& world, std::string& trace, char id) {
    world.system<>().kind<phase::Gameplay>().immediate().run([&world, &trace, id](flecs::iter& it) {
        trace += id;
        if (id == 'A' && it.delta_time() == 0.25f)
            RegisterTrace(world, trace, 'C');
    });
}

void NativeSystems() {
    Sprite first, second;
    SpriteAnimationClip clip({{first, 0.25}, {second, 0.25}});
    SpriteAnimationLibrary library;
    library.AddClip("play", clip);
    Localization localization;
    std::string trace;
    flecs::world world;
    // Import in reverse execution order and check that repeated imports are idempotent.
    auto& rendering = world.import<RenderModule>().get_mut<RenderModule>().Rendering;
    CHECK(&world.import<RenderModule>().get_mut<RenderModule>().Rendering == &rendering);
    world.import<AnimationModule>();
    world.import<AnimationModule>();
    world.emplace<LocalizationModule::Resources>(localization);
    world.import<LocalizationModule>();
    slop::RunFrame(world, 0);

    auto label = world.entity();
    label.emplace<LocalizedText>("score");
    label.add<Label>();
    auto sprite = world.entity();
    sprite.add<Transform>();
    sprite.add<SpriteRenderer>();
    auto& animator = sprite.emplace<SpriteAnimator>(library).get_mut<SpriteAnimator>();
    animator.OnFrame("play", 1, [&] {
        CHECK(label.get<Label>().Text == "changed");
        CHECK(sprite.get<SpriteRenderer>().Sprite == &second);
        sprite.remove<SpriteAnimator>();
        CHECK(!sprite.has<SpriteAnimator>());
        sprite.get_mut<Transform>().Position.x = 7;
        RegisterTrace(world, trace, 'D');
    });
    animator.OnComplete("play", [&] { trace += 'C'; });
    animator.Play("play");
    slop::RunFrame(world, 0);
    CHECK(sprite.get<SpriteRenderer>().Sprite == &first);
    slop::RunFrame(world, 0.125f);
    CHECK(sprite.get<SpriteRenderer>().Sprite == &first);
    label.get_mut<LocalizedText>().SetKey("changed");
    slop::RunFrame(world, 0.375f);
    CHECK(trace == "C");
    CHECK(!sprite.has<SpriteAnimator>());
    CHECK(rendering.GetScene().SpriteItems.size() == 1);
    CHECK(rendering.GetScene().SpriteItems.front().ModelToWorld[3].x == 7);
    CHECK(slop::DestroyEntity(world, sprite));
    slop::RunFrame(world, 0);
    CHECK(trace == "CD");
    CHECK(rendering.GetScene().SpriteItems.empty());
}

struct SpawnSystem {
    RenderSystem* Rendering = nullptr;
    void Update(flecs::world& world) {
        if (!Rendering) {
            auto sprite = world.entity();
            sprite.ensure<Transform>().Position.x = 4;
            sprite.add<SpriteRenderer>();
            Rendering = &world.import<RenderModule>().get_mut<RenderModule>().Rendering;
        }
    }
};

void LateModuleImport() {
    flecs::world world;
    world.import<CoreModule>();
    SpawnSystem spawn;
    world.system<>().kind<phase::Gameplay>().immediate().run(
        [&](flecs::iter&) { spawn.Update(world); });
    slop::RunFrame(world, 0);
    CHECK(spawn.Rendering != nullptr);
    CHECK(spawn.Rendering->GetScene().SpriteItems.empty());
    slop::RunFrame(world, 0);
    const auto& items = spawn.Rendering->GetScene().SpriteItems;
    CHECK(items.size() == 1);
    CHECK(items.front().ModelToWorld[3].x == 4);
}

using slop::test::TestInput;

void DropdownInput() {
    Canvas2D canvas({120, 100});
    canvas.Begin({120, 100});
    TestInput input;
    flecs::world world;
    world.emplace<UIResources>(canvas, &input);
    world.import<UIModule>();
    auto background = world.entity().set<Control>({.OffsetMax = {0, -40}}).add<Button>();
    auto trigger = world.entity().set<Control>({.OffsetMin = {10, 60}, .OffsetMax = {-10, -20}})
                       .add<Button>().add<Dropdown>();
    auto& menu = trigger.get_mut<Dropdown>();
    menu.OpenAbove = true;
    menu.Options = {"One", "Two"};
    menu.Selected = 0;
    auto click = [&](float y) {
        input.Pointer = {30, y};
        input.Press = input.Release = true;
        RunFrame(world, 0);
        input.Press = input.Release = false;
    };
    click(70);
    CHECK(menu.Open);
    click(50);
    CHECK(!menu.Open && menu.Changed && menu.Confirmed && menu.Selected == 1);
    CHECK(!background.get<Button>().Clicked);
    click(70);
    click(5);
    CHECK(!menu.Open && !menu.Changed && !menu.Confirmed && !background.get<Button>().Clicked);

    click(70);
    input.KeyPress = Key::TAB;
    RunFrame(world, 0);
    CHECK(menu.Focused == 0);
    input.KeyPress = Key::ENTER;
    RunFrame(world, 0);
    CHECK(menu.Changed && menu.Selected == 0 && !menu.Open);
    menu.SetOpen(true);
    input.KeyPress = Key::TAB;
    input.Shift = true;
    RunFrame(world, 0);
    CHECK(menu.Focused == 1);
    input.KeyPress = Key::ESCAPE;
    RunFrame(world, 0);
    CHECK(!menu.Open && !menu.Changed && menu.Selected == 0);
    input.KeyPress.reset();
    menu.OpenAbove = false;
    click(70);
    click(90);
    CHECK(menu.Confirmed && !menu.Changed && menu.Selected == 0);
}

void SliderInput() {
    Canvas2D canvas({120, 40});
    canvas.Begin({120, 40});
    TestInput input;
    flecs::world world;
    world.emplace<UIResources>(canvas, &input);
    world.import<UIModule>();
    auto entity = world.entity().set<Control>({.OffsetMin = {5, 10}, .OffsetMax = {-5, -10}})
                      .set<Slider>({.Max = 100, .Step = 1, .WheelStep = 5});
    const auto& slider = entity.get<Slider>();
    input.Pointer = {60.4f, 20};
    input.Press = true;
    RunFrame(world, 0);
    CHECK(slider.Hovered && slider.Dragging && slider.Value == 50);
    CHECK(slider.Changed && !slider.Committed);
    CHECK(canvas.GetScene().SpriteItems.size() == 4);

    input.Press = false;
    input.Held = true;
    input.Pointer = {119, 36};
    RunFrame(world, 0);
    CHECK(!slider.Hovered && slider.Dragging && slider.Value == 100);
    input.Held = false;
    input.Release = true;
    RunFrame(world, 0);
    CHECK(!slider.Dragging && !slider.Changed && slider.Committed);

    input.Release = false;
    input.Pointer = {60, 20};
    input.Wheel = -1;
    RunFrame(world, 0);
    CHECK(slider.Value == 95 && slider.Changed && slider.Committed);
    input.Wheel = 0;
    input.Press = true;
    input.Pointer = {6, 20};
    RunFrame(world, 0);
    CHECK(slider.Value == 0 && slider.Dragging);
    world.get_mut<UIInputSystem>().SetModalRoot(world.entity());
    input.Press = false;
    input.Release = true;
    RunFrame(world, 0);
    CHECK(!slider.Committed && !slider.Dragging && !slider.Hovered);
    input.Release = false;
    input.Wheel = 1;
    RunFrame(world, 0);
    CHECK(slider.Value == 0 && !slider.Changed);
}

void ModalInput() {
    Canvas2D canvas({100, 100});
    canvas.Begin({100, 100});
    TestInput input;
    flecs::world world;
    world.emplace<UIResources>(canvas, &input);
    world.import<UIModule>();
    auto background = world.entity().add<Control>().add<Button>();
    input.Press = true;
    RunFrame(world, 0);
    CHECK(background.get<Button>().Down);

    auto modal = world.entity().add<SceneIdentity>();
    world.get_mut<UIInputSystem>().SetModalRoot(modal);
    input.Press = false;
    input.Release = true;
    RunFrame(world, 0);
    CHECK(!background.get<Button>().Hovered && !background.get<Button>().Clicked);

    auto group = world.entity().child_of(modal);
    auto action = world.entity().child_of(group).add<Control>().add<Button>();
    input.Press = true;
    input.Release = false;
    RunFrame(world, 0);
    CHECK(action.get<Button>().Down && !background.get<Button>().Hovered);
    input.Press = false;
    input.Release = true;
    RunFrame(world, 0);
    CHECK(action.get<Button>().Clicked && !background.get<Button>().Clicked);

    modal.get_mut<SceneIdentity>().Visible = false;
    input.Release = false;
    RunFrame(world, 0);
    CHECK(background.get<Button>().Hovered && !action.get<Button>().Hovered);
}

void CameraAndLights() {
    TestInput input;
    flecs::world world;
    world.emplace<InputState>(input);
    const auto& scene = world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
    world.import<CameraModule>();
    auto camera = world.entity();
    camera.ensure<Transform>().Position.z = 3;
    camera.add<Camera>();
    camera.add<ActiveCamera>();
    camera.ensure<FlyCameraController>().EnableLightPreview = true;
    auto flashlight = slop::AddChild(camera);
    flashlight.add<Transform>();
    flashlight.add<SpotLight>();
    auto point = slop::AddChild(camera);
    point.ensure<Transform>().Position.x = 1;
    point.add<PointLight>();
    world.entity().ensure<DirectionalLight>().SurfaceToLight = {0, 1, 0};

    input.Forward = input.Look = true;
    input.Delta = {750, 0};
    slop::RunFrame(world, 0.25f);
    CHECK(world.delta_time() == 0.25f);
    CHECK(input.Captured);
    CHECK(scene.View && !scene.PreviewLight);
    CHECK(scene.Sun && scene.Sun->SurfaceToLight.y == 1);
    CHECK(scene.View->GetPosition().z == 2.25f);
    CHECK(scene.View->GetForward().z == -1);
    CHECK(scene.SpotLights.size() == 1);
    CHECK(scene.SpotLights.front().Position == scene.View->GetPosition());

    input.Forward = false;
    slop::RunFrame(world, 0);
    CHECK(scene.View->GetForward().x > 0.99f);
    CHECK(glm::distance(scene.SpotLights.front().Forward, scene.View->GetForward()) < 1e-5f);
    CHECK(scene.PointLights.size() == 1);
    CHECK(std::abs(scene.PointLights.front().Position.z - 3.25f) < 1e-5f);

    input.Preview = input.Forward = true;
    slop::RunFrame(world, 1);
    CHECK(scene.PreviewLight && !input.Captured);
    CHECK(scene.View->GetPosition().z == 2.25f);
    CHECK(scene.SpotLights.front().Forward.x > 0.99f);
    input.Preview = input.Look = false;
    input.Reset = true;
    slop::RunFrame(world, 0);
    CHECK(!scene.PreviewLight && scene.View->GetPosition().z == 3);
    CHECK(scene.SpotLights.front().Forward.z == -1);

    CHECK(slop::DestroyEntity(world, camera));
    slop::RunFrame(world, 0);
    CHECK(!scene.View && !scene.PreviewLight);
    CHECK(scene.SpotLights.front().Position == glm::vec3(0));

    CHECK(slop::DestroyEntity(world, point));
    auto fixed = world.entity();
    fixed.ensure<PointLight>().Position.x = 9;
    slop::RunFrame(world, 0);
    CHECK(scene.PointLights.size() == 1 && scene.PointLights.front().Position.x == 9);
}

void ActiveCameraSelection() {
    flecs::world world;
    const auto& scene = world.import<RenderModule>().get_mut<RenderModule>().Rendering.GetScene();
    auto parent = world.entity();
    parent.ensure<Transform>().Position.x = 7;
    auto first = slop::AddChild(parent);
    first.ensure<Transform>().Position.x = 1;
    first.ensure<Camera>().SetOrthographic(10, 0.1f, 100);
    first.add<ActiveCamera>();
    auto second = world.entity();
    second.ensure<Transform>().Position.x = 2;
    second.add<Camera>();
    slop::RunFrame(world, 0);
    CHECK(scene.View && scene.View->GetPosition().x == 8);
    CHECK(scene.View->GetProjectionType() == ProjectionType::ORTHOGRAPHIC);
    second.add<ActiveCamera>();
    try {
        slop::RunFrame(world, 0);
        CHECK(false);
    } catch (const log::FatalError&) {
        first.remove<ActiveCamera>();
        CHECK(!first.has<ActiveCamera>());
    }
    slop::RunFrame(world, 0);
    CHECK(scene.View && scene.View->GetPosition().x == 2);
    CHECK(scene.View->GetProjectionType() == ProjectionType::PERSPECTIVE);
}

void CallbackFailure() {
    Sprite frame;
    SpriteAnimationClip clip({{frame, 0.25}});
    SpriteAnimationLibrary library;
    library.AddClip("play", clip);
    flecs::world world;
    world.import<AnimationModule>();
    world.import<RenderModule>();
    auto sprite = world.entity();
    sprite.add<SpriteRenderer>();
    auto& animator = sprite.emplace<SpriteAnimator>(library).get_mut<SpriteAnimator>();
    try {
        slop::RunFrame(world, -1);
        CHECK(false);
    } catch (const log::FatalError&) {
        CHECK(sprite.is_alive());
    }
    animator.OnComplete("play", [] { throw std::runtime_error("animation failed"); });
    animator.Play("play");
    try {
        slop::RunFrame(world, 0.25f);
        CHECK(false);
    } catch (const std::runtime_error& error) {
        CHECK(std::string(error.what()) == "animation failed");
    }
    slop::RunFrame(world, 0);
}

struct NativeMovement {
    explicit NativeMovement(flecs::world& ecs) {
        ecs.system<Transform>().kind<phase::Gameplay>().each(
            [](Transform& transform) { transform.Position.x += 2; });
    }
};

void NativeGameplayModule() {
    flecs::world world;
    world.import<TransformModule>();
    world.import<NativeMovement>();
    auto player = world.entity();
    player.add<Transform>();
    slop::RunFrame(world, 0);
    CHECK(player.get<Transform>().WorldMatrix[3].x == 2);
}

void FramePhaseOrder() {
    std::string trace;
    flecs::world world;
    world.import<CoreModule>();
    // App installs input before the client registers its systems.
    world.system<>().kind<phase::BeginFrame>().run([&](flecs::iter&) { trace += "input "; });
    world.system<>().kind<phase::Overlay>().run([&](flecs::iter&) { trace += "overlay"; });
    world.system<>().kind<phase::UIRender>().run([&](flecs::iter&) { trace += "ui "; });
    world.system<>().kind<phase::Gameplay>().run([&](flecs::iter&) { trace += "game "; });
    world.system<>().kind<phase::BeginFrame>().run([&](flecs::iter&) { trace += "client "; });

    slop::RunFrame(world, 0.1f);
    CHECK(trace == "input client game ui overlay");
}

void RecycledSystemIds() {
    std::string trace;
    flecs::world world;
    world.import<CoreModule>();
    auto temporary = world.entity();
    CHECK(slop::DestroyEntity(world, temporary));
    RegisterTrace(world, trace, 'A');
    RegisterTrace(world, trace, 'B');
    slop::RunFrame(world, 0.25f);
    CHECK(trace == "AB");
    trace.clear();
    slop::RunFrame(world, 0.5f);
    CHECK(trace == "ABC");
}

void ClippedSprite() {
    Canvas2D canvas({100, 100});
    canvas.Begin({200, 200});
    Sprite sprite;
    sprite.UVMin = {.25f, .5f};
    sprite.UVMax = {.75f, 1.f};
    const auto& items = canvas.GetScene().SpriteItems;
    canvas.DrawSpriteClipped(sprite, {10, 20}, {40, 20}, {20, 0}, {60, 30});
    CHECK(items.size() == 1);
    CHECK(items[0].Size == glm::vec2(30, 10));
    CHECK(items[0].ModelToWorld[3] == glm::vec4(35, -25, 0, 1));
    CHECK(items[0].UVMin == glm::vec2(.375f, .5f));
    CHECK(items[0].UVMax == glm::vec2(.75f, .75f));

    canvas.DrawSpriteClipped(sprite, {10, 20}, {40, 20}, {20, 30}, {60, 50});
    CHECK(items.size() == 2);
    CHECK(items[0].UVMax.y == items[1].UVMin.y);
    CHECK(items[1].UVMax == sprite.UVMax);
    canvas.DrawSpriteClipped(sprite, {10, 20}, {40, 20}, {0, 40}, {100, 100});
    canvas.DrawSpriteClipped(sprite, {10, 20}, {0, 20}, {0, 0}, {100, 100});
    CHECK(items.size() == 2);
}

void ParticlePlayback() {
    Canvas2D canvas({100, 100});
    ParticleSystem2D particles;
    const auto draw = [&](float time) {
        canvas.Begin({100, 100});
        particles.Draw(canvas, time);
        return canvas.GetScene().SpriteItems.size();
    };
    particles.Emit(3, .25f, .5f,
                   [](int i, float age) { return ParticleFrame2D{.Size = {float(i), 1 + age}}; });
    CHECK(draw(0) == 0);
    CHECK(draw(.25f) == 2);
    CHECK(draw(.5f) == 2);
    CHECK(canvas.GetScene().SpriteItems[0].Size.y == 1.5f);
    CHECK(draw(.5f) == 2);
    particles.Emit(1, .75f, 1.f, [](int, float) { return ParticleFrame2D{.Size = {2, 2}}; });
    CHECK(draw(.75f) == 1);
    particles.Clear();
    CHECK(draw(0) == 0);
    CHECK(draw(1) == 0);
}
} // namespace

int main() {
    PhysicsWorldLifetime();
    PhysicsWorld3DLifetime();
    PhysicsBody3DLifetime();
    Physics3DScene();
    Physics3DColliderPreview();
    Physics3DMaterial();
    Physics3DCollisions();
    Physics3DTriggers();
    Physics3DFiltering();
    Physics3DRaycast();
    Physics3DShapeCasts();
    Physics3DOverlaps();
    Physics3DCapsule();
    Physics3DSlideAndBounce();
    Physics3DCharacter();
    Physics3DJoints();
    Physics3DJointMotors();
    Physics3DThrow();
    PhysicsBodyLifetime();
    Physics3DFixedStep();
    Physics3DTransformOwnership();
    PhysicsFixedStep();
    PhysicsTransformOwnership();
    PhysicsGameplaySpawn();
    PhysicsCircleMaterial();
    PhysicsBounceAndFriction();
    PhysicsMotion();
    PhysicsCollisions();
    PhysicsTriggers();
    PhysicsFiltering();
    PhysicsRaycast();
    PhysicsShapeCasts();
    PhysicsOverlaps();
    PhysicsDebugDrawing();
    ClippedSprite();
    ParticlePlayback();
    AnimationEasing();
    AnimationSampling();
    AnimationPlayback();
    SceneStackLayout();
    ButtonRendering();
    CanvasButtons();
    DropdownInput();
    SliderInput();
    ModalInput();
    RectangleRendering();
    CircleRendering();
    LineRendering();
    AnimationEvents();
    ParticleEvents();
    PropertyAnimation();
    ComponentReflection();
    ComponentsAndQueries();
    TagsAndSceneEntities();
    Hierarchy();
    OrderedChildrenAndDeletion();
    TransformHierarchy();
    FramePhaseOrder();
    RecycledSystemIds();
    NativeGameplayModule();
    NativeSystems();
    LateModuleImport();
    CameraAndLights();
    ActiveCameraSelection();
    CallbackFailure();
}
