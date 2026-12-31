#include "engine/physics/physics_world_3d.h"

#include "engine/components/rigid_body_3d.h"
#include "engine/core/logger.h"
#include "engine/physics/physics_body_3d.h"

#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/RegisterTypes.h>

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <vector>

namespace slop {
namespace {

constexpr double step = 1.0 / 60.0;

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

void PhysicsWorld3D::Simulate() {
    for (int i = 0; i < state_->Steps; ++i) {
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
