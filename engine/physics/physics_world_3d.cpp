#include "engine/physics/physics_world_3d.h"

#include "engine/components/character_controller_3d.h"
#include "engine/components/rigid_body_3d.h"
#include "engine/components/transform.h"
#include "engine/core/logger.h"
#include "engine/physics/physics_body_3d.h"

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/RegisterTypes.h>
#include <cmath>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <utility>
#include <vector>

namespace slop {
namespace {

constexpr double step = 1.0 / 60.0;

struct CharacterRuntime {
    JPH::Ref<JPH::CharacterVirtual> Character;
    float Radius = 0, Height = 0;
};

void MoveCharacter(JPH::PhysicsSystem& system, JPH::TempAllocator& scratch, flecs::entity entity,
                   Transform& pose, CharacterController3D& control, CharacterRuntime& runtime) {
    const float jump = std::exchange(control.JumpSpeed, 0.f);
    const float radius = control.Radius;
    const float height = control.Height;
    if (entity.parent() || entity.has<RigidBody3D>() || !(radius > 0 && height > 2 * radius) ||
        !std::isfinite(height) || !std::isfinite(glm::length(control.DesiredVelocity))) {
        runtime.Character = nullptr;
        control.Grounded = false;
        return;
    }
    const auto p = pose.Position;
    const JPH::RVec3 start{p.x, p.y, p.z};
    auto& character = runtime.Character;
    // Recreate on teleport so the previous floor and falling speed cannot carry over.
    if (!character || radius != runtime.Radius || height != runtime.Height ||
        character->GetPosition() != start) {
        JPH::CharacterVirtualSettings settings;
        settings.mShape = new JPH::CapsuleShape(height * .5f - radius, radius);
        settings.mShapeOffset = JPH::Vec3(0, height * .5f, 0);
        settings.mSupportingVolume = JPH::Plane(JPH::Vec3::sAxisY(), -radius);
        character = new JPH::CharacterVirtual(&settings, start, JPH::Quat::sIdentity(), entity.id(),
                                              &system);
        runtime.Radius = radius;
        runtime.Height = height;
    }
    using Ground = JPH::CharacterBase::EGroundState;
    character->UpdateGroundVelocity();
    auto velocity = JPH::Vec3(0, character->GetLinearVelocity().GetY(), 0);
    if (character->GetGroundState() == Ground::OnGround) {
        velocity = character->GetGroundVelocity();
        if (jump > 0 && std::isfinite(jump))
            velocity += JPH::Vec3::sAxisY() * jump;
    }
    velocity += JPH::Vec3(control.DesiredVelocity.x, 0, control.DesiredVelocity.y);
    const auto gravity = system.GetGravity();
    character->SetLinearVelocity(velocity + gravity * float(step));
    character->ExtendedUpdate(float(step), gravity, {},
                              system.GetDefaultBroadPhaseLayerFilter(PhysicsBody3D::Moving),
                              system.GetDefaultLayerFilter(PhysicsBody3D::Moving),
                              QueryFilter3D(control.Filter), {}, scratch);
    const auto result = character->GetPosition();
    pose.Position = {result.GetX(), result.GetY(), result.GetZ()};
    control.Grounded = character->GetGroundState() == Ground::OnGround;
}

void Trace(const char* format, ...) {
    char message[1024]{};
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    log::Info("Jolt: {}", message);
}

// Jolt's factory and type registry are process-wide, even for independent Flecs worlds.
class JoltRegistration final {
public:
    JoltRegistration() {
        std::lock_guard lock(mutex_);
        if (users_ == 0) {
            JPH::RegisterDefaultAllocator();
            previous_trace_ = JPH::Trace;
            JPH::Trace = Trace;
            JPH::Factory::sInstance = new JPH::Factory();
            JPH::RegisterTypes();
        }
        ++users_;
    }

    ~JoltRegistration() {
        std::lock_guard lock(mutex_);
        if (--users_ == 0) {
            JPH::UnregisterTypes();
            delete JPH::Factory::sInstance;
            JPH::Factory::sInstance = nullptr;
            JPH::Trace = previous_trace_;
        }
    }

    JoltRegistration(const JoltRegistration&) = delete;
    JoltRegistration& operator=(const JoltRegistration&) = delete;

private:
    inline static std::mutex mutex_;
    inline static unsigned users_ = 0;
    inline static JPH::TraceFunction previous_trace_ = nullptr;
};

template <typename Event> void EmitContact(flecs::entity a, flecs::entity b) {
    a.emit<Event>({b});
    b.emit<Event>({a});
}

// Our single-threaded Jolt job system calls these while bodies are locked.
struct ContactListener final : JPH::ContactListener {
    struct Contact {
        JPH::BodyID First;
        JPH::BodyID Second;
        bool Enter;
    };
    std::vector<Contact> Pending;

    void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold&,
                        JPH::ContactSettings&) override {
        Pending.push_back({a.GetID(), b.GetID(), true});
    }

    void OnContactRemoved(const JPH::SubShapeIDPair& pair) override {
        Pending.push_back({pair.GetBody1ID(), pair.GetBody2ID(), false});
    }
};

} // namespace

struct PhysicsWorld3D::State {
    // Registration and layer tables must outlive the system that references them.
    JoltRegistration Registration;
    JPH::BroadPhaseLayerInterfaceTable Layers{2, 2};
    JPH::ObjectLayerPairFilterTable Pairs{2};
    JPH::ObjectVsBroadPhaseLayerFilterTable BroadPhaseFilter;
    JPH::TempAllocatorImplWithMallocFallback Scratch{4 * 1024 * 1024};
    JPH::JobSystemSingleThreaded Jobs{JPH::cMaxPhysicsJobs};
    ContactListener Contacts;
    JPH::PhysicsSystem System;
    double Accumulator = 0;
    int Steps = 0;

    State() : BroadPhaseFilter(CreateFilter()) {
        constexpr unsigned max_bodies = 4096;
        constexpr unsigned max_pairs = 16384;
        constexpr unsigned max_contacts = 4096;
        System.Init(max_bodies, 0, max_pairs, max_contacts, Layers, BroadPhaseFilter, Pairs);
        System.SetContactListener(&Contacts);
    }

    JPH::ObjectVsBroadPhaseLayerFilterTable CreateFilter() {
        constexpr auto stationary = PhysicsBody3D::Stationary;
        constexpr auto moving = PhysicsBody3D::Moving;
        Layers.MapObjectToBroadPhaseLayer(stationary, JPH::BroadPhaseLayer(0));
        Layers.MapObjectToBroadPhaseLayer(moving, JPH::BroadPhaseLayer(1));
        Pairs.EnableCollision(stationary, moving);
        Pairs.EnableCollision(moving, moving);
        return {Layers, 2, Pairs, 2};
    }
};

JPH::PhysicsSystem& PhysicsBody3D::System(PhysicsWorld3D& world) { return world.state_->System; }

const JPH::PhysicsSystem& PhysicsBody3D::System(const PhysicsWorld3D& world) {
    return world.state_->System;
}

PhysicsWorld3D::PhysicsWorld3D() : state_(std::make_unique<State>()) {}
PhysicsWorld3D::~PhysicsWorld3D() = default;

glm::vec3 PhysicsWorld3D::GetGravity() const {
    const auto gravity = state_->System.GetGravity();
    return {gravity.GetX(), gravity.GetY(), gravity.GetZ()};
}

void PhysicsWorld3D::SetGravity(glm::vec3 gravity) {
    state_->System.SetGravity({gravity.x, gravity.y, gravity.z});
}

void PhysicsWorld3D::Prepare(float delta_seconds) {
    // Bound catch-up after a pause, retaining the remainder for the next frame.
    state_->Accumulator += std::clamp(delta_seconds, 0.f, .25f);
    state_->Steps = static_cast<int>(state_->Accumulator / step);
    state_->Accumulator -= state_->Steps * step;
}

float PhysicsWorld3D::SimulationTime() const { return static_cast<float>(state_->Steps * step); }

void PhysicsWorld3D::RegisterCharacters(flecs::world& world) {
    world.component<CharacterRuntime>();
    world.observer<const CharacterController3D>()
        .event(flecs::OnAdd)
        .yield_existing()
        .each([](flecs::entity e, const CharacterController3D&) { e.add<CharacterRuntime>(); });
    world.observer<const CharacterController3D>()
        .event(flecs::OnRemove)
        .each([](flecs::entity e, const CharacterController3D&) {
            if (!ecs_is_fini(e.world().c_ptr()))
                e.remove<CharacterRuntime>();
        });
}

void PhysicsWorld3D::Simulate(flecs::world world) {
    for (int i = 0; i < state_->Steps; ++i) {
        world.each<CharacterController3D>([&](flecs::entity e, CharacterController3D& control) {
            if (auto* pose = e.try_get_mut<Transform>())
                MoveCharacter(state_->System, state_->Scratch, e, *pose, control,
                              e.get_mut<CharacterRuntime>());
        });
        const auto error =
            state_->System.Update(static_cast<float>(step), 1, &state_->Scratch, &state_->Jobs);
        if (error != JPH::EPhysicsUpdateError::None)
            log::Error("Jolt update failed (flags {})", static_cast<unsigned>(error));
    }
}

void PhysicsWorld3D::DispatchContacts(flecs::world world) {
    const auto& bodies = state_->System.GetBodyLockInterfaceNoLock();
    for (const auto& contact : state_->Contacts.Pending) {
        // Removal can arrive one update after a body was destroyed or replaced.
        const auto* first = bodies.TryGetBody(contact.First);
        const auto* second = bodies.TryGetBody(contact.Second);
        if (!first || !second)
            continue;

        auto a = world.entity(first->GetUserData());
        auto b = world.entity(second->GetUserData());
        if (first->IsSensor() || second->IsSensor()) {
            if (contact.Enter)
                EmitContact<TriggerEnter3D>(a, b);
            else
                EmitContact<TriggerExit3D>(a, b);
        } else if (contact.Enter) {
            EmitContact<CollisionEnter3D>(a, b);
        } else {
            EmitContact<CollisionExit3D>(a, b);
        }
    }
    state_->Contacts.Pending.clear();
}

} // namespace slop
