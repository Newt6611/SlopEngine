#include "engine/physics/physics_joints_3d.h"

#include "engine/components/joint_3d.h"
#include "engine/ecs/phases.h"
#include "engine/physics/physics_body_3d.h"
#include "engine/physics/physics_world_3d.h"

#include <Jolt/Physics/Constraints/FixedConstraint.h>
#include <Jolt/Physics/Constraints/HingeConstraint.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>

#include <cmath>

namespace slop {
namespace {
JPH::PhysicsSystem& System(flecs::entity entity) {
    return PhysicsBody3D::System(entity.world().get_mut<PhysicsWorld3D>());
}

struct Frame {
    JPH::RVec3 Point;
    JPH::Vec3 X, Y;
};

Frame LocalFrame(const JointFrame3D& frame, const PhysicsBody3D& body, JPH::BodyInterface& bodies) {
    const auto p = frame.Anchor * body.Scale;
    const auto q = glm::normalize(frame.Rotation);
    const JPH::Quat rotation(q.x, q.y, q.z, q.w);
    return {JPH::RVec3(JPH::Vec3(p.x, p.y, p.z) - bodies.GetShape(body.Body)->GetCenterOfMass()),
            rotation.RotateAxisX(), rotation.RotateAxisY()};
}

bool Valid(const JointFrame3D& frame) {
    const float length = glm::length(frame.Rotation);
    return length > 0 && std::isfinite(length) && std::isfinite(glm::length(frame.Anchor));
}

JPH::TwoBodyConstraint* Create(JPH::BodyInterface& bodies, const Joint3D& joint,
                               const PhysicsBody3D& first, const PhysicsBody3D& second) {
    if (!Valid(joint.ConnectedFrame) || !Valid(joint.LocalFrame))
        return nullptr;
    const auto a = LocalFrame(joint.ConnectedFrame, first, bodies);
    const auto b = LocalFrame(joint.LocalFrame, second, bodies);
    auto create = [&](auto& settings) {
        settings.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
        settings.mNumVelocityStepsOverride = joint.VelocitySteps;
        settings.mNumPositionStepsOverride = joint.PositionSteps;
        return bodies.CreateConstraint(&settings, first.Body, second.Body);
    };
    if (joint.Type == JointType3D::FIXED) {
        JPH::FixedConstraintSettings settings;
        settings.mPoint1 = a.Point;
        settings.mPoint2 = b.Point;
        settings.mAxisX1 = a.X;
        settings.mAxisY1 = a.Y;
        settings.mAxisX2 = b.X;
        settings.mAxisY2 = b.Y;
        return create(settings);
    }

    constexpr float pi = glm::pi<float>();
    if (!(joint.MinAngle >= -pi && joint.MinAngle <= 0 && joint.MaxAngle >= 0 &&
          joint.MaxAngle <= pi))
        return nullptr;
    if (joint.Type == JointType3D::HINGE) {
        if (joint.MinAngle == joint.MaxAngle)
            return nullptr;
        JPH::HingeConstraintSettings settings;
        settings.mPoint1 = a.Point;
        settings.mPoint2 = b.Point;
        settings.mHingeAxis1 = a.X;
        settings.mNormalAxis1 = a.Y;
        settings.mHingeAxis2 = b.X;
        settings.mNormalAxis2 = b.Y;
        settings.mLimitsMin = joint.MinAngle;
        settings.mLimitsMax = joint.MaxAngle;
        return create(settings);
    }

    if (!(joint.SwingHalfAngle >= 0 && joint.SwingHalfAngle <= pi))
        return nullptr;
    JPH::SwingTwistConstraintSettings settings;
    settings.mPosition1 = a.Point;
    settings.mPosition2 = b.Point;
    settings.mTwistAxis1 = a.X;
    settings.mPlaneAxis1 = a.Y;
    settings.mTwistAxis2 = b.X;
    settings.mPlaneAxis2 = b.Y;
    settings.mTwistMinAngle = joint.MinAngle;
    settings.mTwistMaxAngle = joint.MaxAngle;
    settings.mNormalHalfConeAngle = settings.mPlaneHalfConeAngle = joint.SwingHalfAngle;
    return create(settings);
}

void Drive(JPH::TwoBodyConstraint& link, const JointMotor3D* motor) {
    const bool enabled = motor && motor->Stiffness > 0 && motor->Damping >= 0 &&
                         motor->MaxTorque > 0 && glm::length(motor->Target) > 0 &&
                         std::isfinite(motor->Stiffness + motor->Damping + motor->MaxTorque +
                                       glm::length(motor->Target));
    const auto state = enabled ? JPH::EMotorState::Position : JPH::EMotorState::Off;
    JPH::MotorSettings settings;
    JPH::Quat target = JPH::Quat::sIdentity();
    if (enabled) {
        settings.mSpringSettings = {JPH::ESpringMode::StiffnessAndDamping, motor->Stiffness,
                                    motor->Damping};
        settings.SetTorqueLimit(motor->MaxTorque);
        const auto q = glm::normalize(motor->Target);
        target = JPH::Quat(q.x, q.y, q.z, q.w);
    }
    switch (link.GetSubType()) {
    case JPH::EConstraintSubType::Hinge: {
        auto& hinge = static_cast<JPH::HingeConstraint&>(link);
        hinge.GetMotorSettings() = settings;
        hinge.SetTargetOrientationBS(target);
        hinge.SetMotorState(state);
        break;
    }
    case JPH::EConstraintSubType::SwingTwist: {
        auto& swing = static_cast<JPH::SwingTwistConstraint&>(link);
        swing.GetSwingMotorSettings() = swing.GetTwistMotorSettings() = settings;
        swing.SetTargetOrientationBS(target);
        swing.SetTwistMotorState(state);
        swing.SetSwingMotorState(state);
        break;
    }
    case JPH::EConstraintSubType::SixDOF: {
        auto& world = static_cast<JPH::SixDOFConstraint&>(link);
        using Axis = JPH::SixDOFConstraint::EAxis;
        for (auto axis : {Axis::RotationX, Axis::RotationY, Axis::RotationZ}) {
            world.GetMotorSettings(axis) = settings;
            world.SetMotorState(axis, state);
        }
        world.SetTargetOrientationBS(target);
        break;
    }
    default:
        break;
    }
}
} // namespace

void PhysicsJoints3D::Remove(flecs::entity owner) {
    auto it = active_.find(owner.id());
    if (it == active_.end())
        return;
    auto& system = System(owner);
    system.GetBodyInterface().ActivateConstraint(it->second);
    system.RemoveConstraint(it->second);
    active_.erase(it);
}

void PhysicsJoints3D::BeforeDestroyBody(flecs::entity body) {
    auto& system = System(body);
    std::erase_if(active_, [&](const auto& entry) {
        auto* joint = entry.second;
        if (entry.first != body.id() && joint->GetBody1()->GetUserData() != body.id())
            return false;
        system.GetBodyInterface().ActivateConstraint(joint);
        system.RemoveConstraint(joint);
        return true;
    });
}

void PhysicsJoints3D::Register(flecs::world& ecs) {
    ecs.emplace<PhysicsJoints3D>();
    auto& joints = ecs.get_mut<PhysicsJoints3D>();
    ecs.observer<const Joint3D>()
        .event(flecs::OnSet)
        .event(flecs::OnRemove)
        .each([](flecs::entity entity, const Joint3D&) {
            if (!ecs_is_fini(entity.world().c_ptr()))
                entity.world().get_mut<PhysicsJoints3D>().Remove(entity);
        });

    ecs.observer<const JointMotor3D>()
        .event(flecs::OnSet)
        .event(flecs::OnRemove)
        .each([&joints](flecs::iter& it, std::size_t i, const JointMotor3D& motor) {
            if (ecs_is_fini(it.world().c_ptr()))
                return;
            auto owner = it.entity(i);
            auto found = joints.active_.find(owner.id());
            if (found == joints.active_.end())
                return;
            Drive(*found->second, it.event() == flecs::OnRemove ? nullptr : &motor);
            System(owner).GetBodyInterface().ActivateConstraint(found->second);
        });

    // Resolve both IDs after deferred gameplay edits, before stepping Jolt.
    ecs.system<const Joint3D, const PhysicsBody3D>().kind<phase::Physics3D>().each(
        [&joints](flecs::entity owner, const Joint3D& joint, const PhysicsBody3D& body) {
            if (joints.active_.contains(owner.id()) || body.Body.IsInvalid())
                return;
            auto& system = System(owner);
            auto& bodies = system.GetBodyInterface();
            JPH::TwoBodyConstraint* link = nullptr;
            if (joint.Type == JointType3D::WORLD_ORIENTATION) {
                if (bodies.GetMotionType(body.Body) != JPH::EMotionType::Dynamic)
                    return;
                // All axes are free. Only the three angular motors apply torque.
                JPH::SixDOFConstraintSettings settings;
                settings.mSpace = JPH::EConstraintSpace::LocalToBodyCOM;
                link = bodies.CreateConstraint(&settings, JPH::BodyID{}, body.Body);
            } else {
                if (!joint.Connected || joint.Connected == owner.id() ||
                    !owner.world().is_alive(joint.Connected))
                    return;
                const auto* first = owner.world().entity(joint.Connected).try_get<PhysicsBody3D>();
                if (!first || first->Body.IsInvalid())
                    return;
                if (bodies.GetMotionType(first->Body) != JPH::EMotionType::Dynamic &&
                    bodies.GetMotionType(body.Body) != JPH::EMotionType::Dynamic)
                    return;
                link = Create(bodies, joint, *first, body);
            }
            if (link) {
                if (auto* motor = owner.try_get<JointMotor3D>())
                    Drive(*link, motor);
                system.AddConstraint(link);
                joints.active_.emplace(owner.id(), link);
                bodies.ActivateConstraint(link);
            }
        });
}
} // namespace slop
