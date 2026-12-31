#include "engine/physics/physics_world_3d.h"

#include "engine/core/logger.h"
#include "engine/physics/physics_body_3d.h"

#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/RegisterTypes.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace slop {
namespace {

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

} // namespace

struct PhysicsWorld3D::State {
    // Registration and layer tables must outlive the system that references them.
    JoltRegistration Registration;
    JPH::BroadPhaseLayerInterfaceTable Layers{2, 2};
    JPH::ObjectLayerPairFilterTable Pairs{2};
    JPH::ObjectVsBroadPhaseLayerFilterTable BroadPhaseFilter;
    JPH::PhysicsSystem System;

    State() : BroadPhaseFilter(CreateFilter()) {
        constexpr unsigned max_bodies = 4096;
        constexpr unsigned max_pairs = 16384;
        constexpr unsigned max_contacts = 4096;
        System.Init(max_bodies, 0, max_pairs, max_contacts, Layers, BroadPhaseFilter, Pairs);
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

PhysicsWorld3D::PhysicsWorld3D() : state_(std::make_unique<State>()) {}
PhysicsWorld3D::~PhysicsWorld3D() = default;

glm::vec3 PhysicsWorld3D::GetGravity() const {
    const auto gravity = state_->System.GetGravity();
    return {gravity.GetX(), gravity.GetY(), gravity.GetZ()};
}

void PhysicsWorld3D::SetGravity(glm::vec3 gravity) {
    state_->System.SetGravity({gravity.x, gravity.y, gravity.z});
}

} // namespace slop
