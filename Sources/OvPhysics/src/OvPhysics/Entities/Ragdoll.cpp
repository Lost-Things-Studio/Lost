/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <Jolt/Physics/Constraints/SwingTwistConstraint.h>
#include <Jolt/Physics/PhysicsStepListener.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Ragdoll/Ragdoll.h>
#include <Jolt/Skeleton/Skeleton.h>

#include <OvDebug/Logger.h>

#include <OvPhysics/Entities/Ragdoll.h>
#include <OvPhysics/Settings/PhysicsSettings.h>
#include <OvPhysics/Tools/Conversion.h>

using namespace OvPhysics::Tools;

namespace
{
	constexpr float kMinimumRadius = 0.005f;
	constexpr float kMinimumHalfHeight = 0.001f;

	// The least half height of a capsule, over its radius: a shorter one is a ball. Jolt takes the contact of a short
	// capsule on its side even when it stands on its end: it would sink into the ground by its radius
	constexpr float kLeastHalfHeightShare = 1.0f / 3.0f;

	// How round the edges of a slab are, over half its thickness
	constexpr float kEdgeShare = 0.5f;

	constexpr float kMinimumMass = 0.1f;
	constexpr float kMinimumAxisLength = 0.0001f;
	constexpr float kFriction = 0.8f;
	constexpr float kRestitution = 0.0f;

	// A joint's motors at full strength: a critically damped spring that brings a part back within a few steps, made
	// for the part's inertia about its joint
	constexpr float kMotorFrequency = 15.0f;
	constexpr float kMotorDamping = 1.0f;

	// The root's pull at full strength, stiffer still: it carries the whole body along with its target. It is a joint
	// to the world, solved with the ragdoll's own: the root holds against what its parts do to it
	constexpr float kRootFrequency = 20.0f;
	constexpr float kRootDamping = 1.0f;

	// The root's pull is made for the whole body's mass and inertia, up to this many times the root's own: stiffer,
	// the solver would not keep it steady
	constexpr float kMaxRootLoad = 4.0f;

	// The iterations the ragdoll's joints are solved with while driven, more than the world's: their stiff springs on
	// a chain of light parts need them to settle
	constexpr unsigned kDrivenVelocitySteps = 30;

	// The passes that bring its joints back together and within their ranges at each step, more than the world's: a
	// light part a heavy one falls on, a hand under a trunk, is thrown far past the end of its range
	constexpr unsigned kDrivenPositionSteps = 8;

	// The most iterations the solver can be asked for
	constexpr uint32_t kMostIterations = 255;

	// A target that moves faster than this jumped (a teleport): it is taken as still from there
	constexpr float kMaxTargetSpeed = 30.0f;
	constexpr float kMaxTargetTurnRate = 60.0f;

	// How far past the last step a pose is taken at most: a frame is less than a step ahead of the simulation
	constexpr float kMaxAhead = 0.1f;

	// The time a ragdoll takes to be drawn a step later once its root is let go, or at the frame's time once it is held
	// again: at once, it would stand still for a step, or skip one
	constexpr float kHandoverTime = 0.2f;

	/**
	* A time past the last step, within reason: none if it is not a number
	*/
	float ClampAhead(float p_ahead)
	{
		return std::isfinite(p_ahead) ? std::clamp(p_ahead, 0.0f, kMaxAhead) : 0.0f;
	}

	/**
	* The rotation turning one way by another, as an axis scaled by its angle, the shorter way round
	*/
	JPH::Vec3 RotationVector(const JPH::Quat& p_rotation)
	{
		JPH::Quat rotation = p_rotation.Normalized();
		if (rotation.GetW() < 0.0f)
		{
			rotation = -rotation;
		}

		JPH::Vec3 axis;
		float angle = 0.0f;
		rotation.GetAxisAngle(axis, angle);
		return angle > 0.0f ? axis * angle : JPH::Vec3::sZero();
	}

	/**
	* A rotation turned on at an angular velocity for a while, or back for a time below zero
	*/
	JPH::Quat TurnOn(const JPH::Quat& p_rotation, const JPH::Vec3& p_angularVelocity, float p_time)
	{
		const float rate = p_angularVelocity.Length();
		if (std::abs(rate * p_time) <= 1.0e-6f)
		{
			return p_rotation;
		}

		return (JPH::Quat::sRotation(p_angularVelocity / rate, rate * p_time) * p_rotation).Normalized();
	}

	/**
	* How far a rotation is from another, in radians
	*/
	float AngleBetween(const JPH::Quat& p_from, const JPH::Quat& p_to)
	{
		return RotationVector(p_from.Conjugated() * p_to).Length();
	}

	/**
	* A turn of a joint's part over its parent, brought back to the end of the joint's range if it is past it
	*/
	JPH::Quat HoldInRange(const JPH::SwingTwistConstraint& p_joint, const JPH::Quat& p_turn)
	{
		const JPH::Quat toParent = p_joint.GetConstraintToBody1Matrix().GetQuaternion();
		const JPH::Quat toPart = p_joint.GetConstraintToBody2Matrix().GetQuaternion();

		JPH::Quat swing;
		JPH::Quat twist;
		(toParent.Conjugated() * p_turn * toPart).Normalized().GetSwingTwist(swing, twist);

		JPH::SwingTwistConstraintPart range;
		range.SetSwingType(JPH::ESwingType::Cone);
		range.SetLimits(
			p_joint.GetTwistMinAngle(), p_joint.GetTwistMaxAngle(),
			-p_joint.GetPlaneHalfConeAngle(), p_joint.GetPlaneHalfConeAngle(),
			-p_joint.GetNormalHalfConeAngle(), p_joint.GetNormalHalfConeAngle()
		);

		JPH::uint clamped = 0;
		range.ClampSwingTwist(swing, twist, clamped);

		return clamped != 0 ? (toParent * swing * twist * toPart.Conjugated()).Normalized() : p_turn;
	}

	/**
	* Sets a motor's spring to a frequency for a mass or an inertia it moves: the spring's own stiffness and damping,
	* which do not depend on the two bodies of its joint alone
	*/
	void SetSpring(JPH::MotorSettings& p_motor, float p_inertia, float p_frequency, float p_damping)
	{
		const float pulsation = 2.0f * std::numbers::pi_v<float> * p_frequency;
		p_motor.mSpringSettings.mMode = JPH::ESpringMode::StiffnessAndDamping;
		p_motor.mSpringSettings.mStiffness = p_inertia * pulsation * pulsation;
		p_motor.mSpringSettings.mDamping = 2.0f * p_damping * p_inertia * pulsation;
	}

	/**
	* An axis asked for across a capsule, squared with it, or any if there is none
	*/
	JPH::Vec3 GetAxisAcross(const std::optional<OvMaths::FVector3>& p_asked, JPH::Vec3Arg p_along)
	{
		const JPH::Vec3 asked = p_asked ? Conversion::ToJoltVector3(*p_asked) : JPH::Vec3::sZero();
		const JPH::Vec3 across = asked - p_along * asked.Dot(p_along);

		return across.Length() > kMinimumAxisLength ? across.Normalized() : p_along.GetNormalizedPerpendicular();
	}

	/**
	* A slab along the segment between two points of the body's space for a part wider than its capsule, a capsule for
	* another, or a ball in its middle if it is hardly longer than it is wide
	*/
	JPH::Ref<JPH::Shape> CreatePartShape(const OvPhysics::Settings::RagdollPartSettings& p_part)
	{
		const JPH::Vec3 start = Conversion::ToJoltVector3(p_part.capsuleStart);
		const JPH::Vec3 end = Conversion::ToJoltVector3(p_part.capsuleEnd);
		const JPH::Vec3 axis = end - start;
		const float length = axis.Length();
		const float radius = std::max(p_part.radius, kMinimumRadius);
		const float halfHeight = std::max(length * 0.5f - radius, kMinimumHalfHeight);

		// Jolt's capsules stand along Y, and the slabs are made to
		const JPH::Vec3 along = length > kMinimumAxisLength ? axis / length : JPH::Vec3::sAxisY();
		JPH::Quat rotation = JPH::Quat::sFromTo(JPH::Vec3::sAxisY(), along);

		JPH::Ref<JPH::Shape> shape;
		if (p_part.width > radius * 2.0f)
		{
			const JPH::Vec3 wide = GetAxisAcross(p_part.widthAxis, along);
			rotation = JPH::Mat44(JPH::Vec4(wide, 0.0f), JPH::Vec4(along, 0.0f), JPH::Vec4(wide.Cross(along), 0.0f), JPH::Vec4(0.0f, 0.0f, 0.0f, 1.0f)).GetQuaternion();
			shape = new JPH::BoxShape(JPH::Vec3(p_part.width * 0.5f, std::max(length * 0.5f, radius), radius), radius * kEdgeShare);
		}
		else if (halfHeight < radius * kLeastHalfHeightShare)
		{
			shape = new JPH::SphereShape(radius);
		}
		else
		{
			shape = new JPH::CapsuleShape(halfHeight, radius);
		}

		const JPH::RotatedTranslatedShapeSettings settings((start + end) * 0.5f, rotation, shape);
		const JPH::ShapeSettings::ShapeResult result = settings.Create();

		return result.IsValid() ? result.Get() : JPH::Ref<JPH::Shape>{};
	}

	/**
	* The joint between a part and its parent, at the part's origin: the part twists about its own capsule's axis and
	* swings within a cone around it, from the middle of its range or, without one, the pose the ragdoll is created in
	*/
	JPH::Ref<JPH::SwingTwistConstraintSettings> CreatePartConstraint(const OvPhysics::Settings::RagdollPartSettings& p_part, const OvPhysics::Settings::RagdollPartSettings& p_parent)
	{
		const JPH::Vec3 axis = Conversion::ToJoltVector3(p_part.capsuleEnd - p_part.capsuleStart);
		const JPH::Vec3 localTwist = axis.Length() > kMinimumAxisLength ? axis.Normalized() : JPH::Vec3::sAxisY();
		const JPH::Vec3 localPlane = GetAxisAcross(p_part.swingAxis, localTwist);
		const JPH::Quat rotation = Conversion::ToJoltQuaternion(p_part.rotation);
		const JPH::Quat middle = p_part.restRotation ?
			(Conversion::ToJoltQuaternion(p_parent.rotation) * Conversion::ToJoltQuaternion(*p_part.restRotation)).Normalized() :
			rotation;
		const JPH::RVec3 position = Conversion::ToJoltVector3(p_part.position);
		const float swing = std::clamp(p_part.swingLimit, 0.0f, std::numbers::pi_v<float>);
		const float across = p_part.swingAxis ? std::clamp(p_part.swingAcrossLimit, 0.0f, std::numbers::pi_v<float>) : swing;
		const float twistLimit = std::clamp(p_part.twistLimit, 0.0f, std::numbers::pi_v<float>);

		JPH::Ref<JPH::SwingTwistConstraintSettings> settings = new JPH::SwingTwistConstraintSettings();
		settings->mSpace = JPH::EConstraintSpace::WorldSpace;
		settings->mPosition1 = settings->mPosition2 = position;
		settings->mTwistAxis1 = middle * localTwist;
		settings->mPlaneAxis1 = middle * localPlane;
		settings->mTwistAxis2 = rotation * localTwist;
		settings->mPlaneAxis2 = rotation * localPlane;

		// Jolt names a swing by the axis it leans towards: the one about the plane's axis goes towards the normal's
		settings->mNormalHalfConeAngle = swing;
		settings->mPlaneHalfConeAngle = across;
		settings->mTwistMinAngle = -twistLimit;
		settings->mTwistMaxAngle = twistLimit;
		return settings;
	}

	/**
	* What a body weighs, how its mass is spread about its centre, and where that centre is in the body's own space
	*/
	struct Bulk
	{
		JPH::MassProperties mass;
		JPH::Vec3 center = JPH::Vec3::sZero();
	};

	/**
	* A body with loads fixed to it. A load whose mass is not above zero, or whose place is not a number, is left out
	*/
	Bulk AddLoads(const Bulk& p_bare, const std::vector<OvPhysics::Settings::RagdollLoad>& p_loads)
	{
		std::vector<std::pair<float, JPH::Vec3>> points{ { p_bare.mass.mMass, p_bare.center } };
		for (const auto& load : p_loads)
		{
			const float distance = OvMaths::FVector3::Length(load.position);

			if (std::isfinite(load.mass) && load.mass > 0.0f && std::isfinite(distance))
			{
				points.emplace_back(load.mass, Conversion::ToJoltVector3(load.position));
			}
		}

		Bulk whole;
		whole.mass.mMass = 0.0f;
		for (const auto& [mass, position] : points)
		{
			whole.mass.mMass += mass;
			whole.center += mass * position;
		}

		whole.center /= whole.mass.mMass;

		// The body's own inertia, and that of each mass away from the centre of them all
		whole.mass.mInertia = p_bare.mass.mInertia;
		for (const auto& [mass, position] : points)
		{
			JPH::MassProperties point;
			point.mMass = mass;
			point.mInertia = JPH::Mat44::sZero();
			point.Translate(position - whole.center);
			whole.mass.mInertia += point.mInertia;
		}

		whole.mass.mInertia.SetColumn4(3, JPH::Vec4(0.0f, 0.0f, 0.0f, 1.0f));
		return whole;
	}
}

struct OvPhysics::Entities::Ragdoll::Implementation final : public JPH::PhysicsStepListener
{
	explicit Implementation(JPH::PhysicsSystem& p_system) : system(p_system) {}

	/**
	* Has the solver go over the joints as many times as asked, or as a driven ragdoll needs. Passive, 0 leaves them the
	* world's
	*/
	void ApplyIterations()
	{
		const unsigned velocity = velocityIterations > 0 ? velocityIterations : (driven ? kDrivenVelocitySteps : 0);
		const unsigned position = positionIterations > 0 ? positionIterations : (driven ? kDrivenPositionSteps : 0);

		for (size_t constraint = 0; ragdoll && constraint < ragdoll->GetConstraintCount(); ++constraint)
		{
			JPH::TwoBodyConstraint* joint = ragdoll->GetConstraint(static_cast<int>(constraint));
			joint->SetNumVelocityStepsOverride(velocity);
			joint->SetNumPositionStepsOverride(position);
		}

		if (rootAnchor)
		{
			rootAnchor->SetNumVelocityStepsOverride(velocity);
		}
	}

	/**
	* Sets a joint's motors from its part's strength, off while the ragdoll is not driven
	* @param p_part
	*/
	void ApplyMotor(size_t p_part)
	{
		const int constraintIndex = p_part < strengths.size() ? settings->GetConstraintIndexForBodyIndex(static_cast<int>(p_part)) : -1;
		if (constraintIndex < 0)
		{
			return;
		}

		auto* constraint = static_cast<JPH::SwingTwistConstraint*>(ragdoll->GetConstraint(constraintIndex));
		const float strength = driven ? strengths[p_part] : 0.0f;

		if (strength <= 0.0f)
		{
			constraint->SetSwingMotorState(JPH::EMotorState::Off);
			constraint->SetTwistMotorState(JPH::EMotorState::Off);
			return;
		}

		SetJointSprings(p_part, system.GetBodyInterface());
		constraint->SetSwingMotorState(JPH::EMotorState::PositionAndVelocity);
		constraint->SetTwistMotorState(JPH::EMotorState::PositionAndVelocity);
	}

	/**
	* The inertia of a part about an axis through a point: its own, and its mass's away from the axis
	* @param p_bodies
	* @param p_part
	* @param p_pivot
	* @param p_axis (normalized)
	*/
	float GetInertia(const JPH::BodyInterface& p_bodies, size_t p_part, JPH::RVec3Arg p_pivot, JPH::Vec3Arg p_axis) const
	{
		const JPH::BodyID body = ragdoll->GetBodyID(static_cast<int>(p_part));
		const JPH::Mat44 inverseInertia = p_bodies.GetInverseInertia(body);
		const JPH::Vec3 arm = JPH::Vec3(p_bodies.GetCenterOfMassPosition(body) - p_pivot);
		const float along = arm.Dot(p_axis);
		const float own = inverseInertia.GetDeterminant3x3() > 0.0f ? p_axis.Dot(inverseInertia.Inversed3x3().Multiply3x3(p_axis)) : 0.0f;

		return own + masses[p_part] * std::max(arm.LengthSq() - along * along, 0.0f);
	}

	/**
	* The inertia a joint's springs are made for, about an axis: its part's and that of every part below it, up to the
	* joint load times the part's own
	* @param p_bodies
	* @param p_part
	* @param p_pivot
	* @param p_axis (normalized)
	*/
	float GetCarriedInertia(const JPH::BodyInterface& p_bodies, size_t p_part, JPH::RVec3Arg p_pivot, JPH::Vec3Arg p_axis) const
	{
		const float own = GetInertia(p_bodies, p_part, p_pivot, p_axis);
		const float most = own * jointLoad;
		float inertia = own;

		for (const size_t part : partsBelow[p_part])
		{
			if (inertia >= most)
			{
				return most;
			}

			inertia += GetInertia(p_bodies, part, p_pivot, p_axis);
		}

		return std::min(inertia, most);
	}

	/**
	* Sets a joint's springs from its part's strength, for the inertia the joint turns in the pose it is in
	* @param p_part
	* @param p_bodies
	*/
	void SetJointSprings(size_t p_part, const JPH::BodyInterface& p_bodies)
	{
		const int constraintIndex = settings->GetConstraintIndexForBodyIndex(static_cast<int>(p_part));
		auto* constraint = static_cast<JPH::SwingTwistConstraint*>(ragdoll->GetConstraint(constraintIndex));
		const JPH::RMat44 frame = p_bodies.GetCenterOfMassTransform(ragdoll->GetBodyID(static_cast<int>(p_part)));
		const JPH::RVec3 pivot = frame * constraint->GetLocalSpacePosition2();

		// The joint twists about its frame's first axis and swings about the two others
		const JPH::Quat axes = frame.GetQuaternion() * constraint->GetConstraintToBody2();
		const float twist = GetCarriedInertia(p_bodies, p_part, pivot, axes.RotateAxisX());
		const float swing = 0.5f * (GetCarriedInertia(p_bodies, p_part, pivot, axes.RotateAxisY()) + GetCarriedInertia(p_bodies, p_part, pivot, axes.RotateAxisZ()));
		const float frequency = kMotorFrequency * strengths[p_part];

		SetSpring(constraint->GetTwistMotorSettings(), twist, frequency, kMotorDamping);
		SetSpring(constraint->GetSwingMotorSettings(), swing, frequency, kMotorDamping);
	}

	/**
	* Sets the root's springs from its strength, for the whole body's mass and its inertia about the root in the pose
	* it is in, up to a few times the root's own
	* @param p_bodies
	*/
	void SetRootSprings(const JPH::BodyInterface& p_bodies)
	{
		const JPH::RMat44 frame = p_bodies.GetCenterOfMassTransform(ragdoll->GetBodyID(0));
		const JPH::Mat44 toRoot = rootAnchor->GetConstraintToBody2Matrix();
		const JPH::RVec3 pivot = frame * toRoot.GetTranslation();
		const float frequency = kRootFrequency * rootStrength;

		float mass = 0.0f;
		for (const float partMass : masses)
		{
			mass += partMass;
		}

		for (int axis = 0; axis < 3; ++axis)
		{
			const auto translation = static_cast<JPH::SixDOFConstraint::EAxis>(JPH::SixDOFConstraint::EAxis::TranslationX + axis);
			SetSpring(rootAnchor->GetMotorSettings(translation), std::min(mass, masses[0] * kMaxRootLoad), frequency, kRootDamping);

			// The rotation motors turn about the root's own frame
			const JPH::Vec3 direction = frame.Multiply3x3(toRoot.GetColumn3(axis)).Normalized();
			float inertia = 0.0f;
			for (size_t part = 0; part < masses.size(); ++part)
			{
				inertia += GetInertia(p_bodies, part, pivot, direction);
			}

			const auto rotation = static_cast<JPH::SixDOFConstraint::EAxis>(JPH::SixDOFConstraint::EAxis::RotationX + axis);
			SetSpring(rootAnchor->GetMotorSettings(rotation), std::min(inertia, GetInertia(p_bodies, 0, pivot, direction) * kMaxRootLoad), frequency, kRootDamping);
		}
	}

	/**
	* Sets the root's joint to the world from the root's strength, off while the ragdoll is not driven
	*/
	void ApplyRootMotor()
	{
		if (!rootAnchor)
		{
			return;
		}

		const bool held = driven && rootStrength > 0.0f;
		if (held)
		{
			SetRootSprings(system.GetBodyInterface());
		}

		for (int axis = 0; axis < JPH::SixDOFConstraint::EAxis::Num; ++axis)
		{
			rootAnchor->SetMotorState(static_cast<JPH::SixDOFConstraint::EAxis>(axis), held ? JPH::EMotorState::PositionAndVelocity : JPH::EMotorState::Off);
		}
	}

	/**
	* Where the root's target stands a while after it was set, moving on as it moved before
	* @param p_time
	* @param p_position
	* @param p_rotation
	*/
	void GetRootTargetAt(float p_time, JPH::RVec3& p_position, JPH::Quat& p_rotation) const
	{
		p_position = rootPosition + JPH::RVec3(rootLinearVelocity * p_time);
		p_rotation = TurnOn(rootRotation, rootAngularVelocity, p_time);
	}

	/**
	* Keeps where the bodies stand before a step, and how far the ragdoll is let go by then: see GetDrawnTime
	* @param p_bodies
	* @param p_step
	*/
	void KeepPoses(const JPH::BodyInterface& p_bodies, float p_step)
	{
		positionsBefore.resize(strengths.size());
		rotationsBefore.resize(strengths.size());

		for (size_t part = 0; part < strengths.size(); ++part)
		{
			p_bodies.GetPositionAndRotation(ragdoll->GetBodyID(static_cast<int>(part)), positionsBefore[part], rotationsBefore[part]);
		}

		const float moved = p_step / kHandoverTime;
		lastStep = p_step;
		letGo = std::clamp(rootStrength > 0.0f ? letGo - moved : letGo + moved, 0.0f, 1.0f);
	}

	/**
	* A time from the last step, within what is known: between the last two while driven, and little past the last. None if
	* it is not a number
	* @param p_time
	*/
	float ClampTime(float p_time) const
	{
		return p_time < 0.0f ? std::max(p_time, driven ? -lastStep : 0.0f) : ClampAhead(p_time);
	}

	/**
	* How a part's body is turned a while past the last step, or before it
	* @param p_part
	* @param p_time
	*/
	JPH::Quat GetTurnAt(size_t p_part, float p_time) const
	{
		const JPH::BodyID body = ragdoll->GetBodyID(static_cast<int>(p_part));
		const JPH::BodyInterface& bodies = system.GetBodyInterface();
		const JPH::Quat rotation = bodies.GetRotation(body);

		return p_time < 0.0f ?
			rotationsBefore[p_part].SLERP(rotation, 1.0f + p_time / lastStep) :
			TurnOn(rotation, bodies.GetAngularVelocity(body), p_time);
	}

	/**
	* How a part is turned a while past the last step, or before it, with its joint within its range, and those above it: a
	* part that goes fast to the end of its range is stopped there by the next step. One the physics leave past it already
	* stays as far
	* @param p_part
	* @param p_time
	*/
	JPH::Quat GetJointedTurnAt(size_t p_part, float p_time) const
	{
		const JPH::Quat turned = GetTurnAt(p_part, p_time);
		const int constraintIndex = p_time > 0.0f ? settings->GetConstraintIndexForBodyIndex(static_cast<int>(p_part)) : -1;

		if (constraintIndex < 0)
		{
			return turned;
		}

		const auto& joint = static_cast<const JPH::SwingTwistConstraint&>(*ragdoll->GetConstraint(constraintIndex));
		const size_t parent = static_cast<size_t>(settings->mSkeleton->GetJoint(static_cast<int>(p_part)).mParentJointIndex);
		const JPH::Quat turn = GetTurnAt(parent, p_time).Conjugated() * turned;
		const JPH::Quat held = HoldInRange(joint, turn);
		const float past = AngleBetween(held, turn);

		JPH::Quat jointed = turn;
		if (past > 0.0f)
		{
			const JPH::Quat now = GetTurnAt(parent, 0.0f).Conjugated() * GetTurnAt(p_part, 0.0f);
			const float pastNow = AngleBetween(HoldInRange(joint, now), now);
			jointed = held.SLERP(turn, std::min(pastNow / past, 1.0f));
		}

		return (GetJointedTurnAt(parent, p_time) * jointed).Normalized();
	}

	/**
	* Before each step, while the ragdoll is driven: holds each part up against gravity as much as the body holds
	* itself (the root's strength) and the part is strong, moves each joint's target and the root's on to the time of
	* the step, with the velocity they move at, and stiffens each spring for the pose. Called from a job of the
	* simulation, which touches no other ragdoll's bodies
	* @param p_context
	*/
	void OnStep(const JPH::PhysicsStepListenerContext& p_context) override
	{
		const float step = p_context.mDeltaTime;
		if (step <= 0.0f)
		{
			return;
		}

		JPH::BodyInterface& bodies = p_context.mPhysicsSystem->GetBodyInterfaceNoLock();
		KeepPoses(bodies, step);

		const JPH::Vec3 gravity = p_context.mPhysicsSystem->GetGravity();

		for (size_t part = 1; part < strengths.size(); ++part)
		{
			const float elapsed = sincePartTarget[part];
			sincePartTarget[part] += step;

			if (strengths[part] <= 0.0f)
			{
				continue;
			}

			const JPH::BodyID body = ragdoll->GetBodyID(static_cast<int>(part));
			bodies.SetLinearVelocity(body, bodies.GetLinearVelocity(body) - gravity * (step * rootStrength * strengths[part]));

			const int constraintIndex = settings->GetConstraintIndexForBodyIndex(static_cast<int>(part));
			if (constraintIndex < 0)
			{
				continue;
			}

			SetJointSprings(part, bodies);

			// The target where it stands now, turning on: the spring pulls to it and to its velocity together. The
			// velocity is in the parent's space, which the joint wants in the part's own
			if (hasPartTarget[part])
			{
				auto* constraint = static_cast<JPH::SwingTwistConstraint*>(ragdoll->GetConstraint(constraintIndex));
				const JPH::Quat target = TurnOn(partTargets[part], partTargetVelocities[part], elapsed);
				constraint->SetTargetOrientationBS(target);
				constraint->SetTargetAngularVelocityBS(target.Conjugated() * partTargetVelocities[part]);
			}
		}

		const float elapsed = sinceRootTarget;
		sinceRootTarget += step;

		if (!hasRootTarget || rootStrength <= 0.0f || !rootAnchor)
		{
			return;
		}

		const JPH::BodyID root = ragdoll->GetBodyID(0);
		bodies.SetLinearVelocity(root, bodies.GetLinearVelocity(root) - gravity * (step * rootStrength));

		JPH::RVec3 targetPosition;
		JPH::Quat targetRotation;
		GetRootTargetAt(elapsed, targetPosition, targetRotation);
		SetRootSprings(bodies);

		// The joint's frame is the world's, standing where the root was when it was made. It turns the root in the
		// root's own frame
		const JPH::Quat toRoot = rootAnchor->GetConstraintToBody2Matrix().GetQuaternion();
		rootAnchor->SetTargetPositionCS(JPH::Vec3(targetPosition - anchorOrigin));
		rootAnchor->SetTargetVelocityCS(rootLinearVelocity);
		rootAnchor->SetTargetOrientationBS(targetRotation);
		rootAnchor->SetTargetAngularVelocityCS((targetRotation * toRoot).Conjugated() * rootAngularVelocity);
	}

	JPH::PhysicsSystem& system;
	JPH::Ref<JPH::RagdollSettings> settings;
	JPH::Ref<JPH::Ragdoll> ragdoll;

	// Each part's mass, and the parts below it, which its joint carries with it
	std::vector<float> masses;
	std::vector<std::vector<size_t>> partsBelow;

	// The share of its range each part's joint has
	std::vector<float> rangeShares;

	// How many times the solver goes over its joints, 0 for the default
	uint32_t velocityIterations = 0;
	uint32_t positionIterations = 0;

	bool driven = false;
	std::vector<float> strengths;
	float rootStrength = 1.0f;
	float jointLoad = 1.0f;

	// Where the bodies stood before the last step while driven, how long it was, and how far the ragdoll is let go, from 0,
	// held at its root, to 1
	std::vector<JPH::RVec3> positionsBefore;
	std::vector<JPH::Quat> rotationsBefore;
	float lastStep = 0.0f;
	float letGo = 0.0f;

	// Each joint's target as last set, how fast it turned since the one before, and the simulation time since
	std::vector<uint8_t> hasPartTarget;
	std::vector<JPH::Quat> partTargets;
	std::vector<JPH::Vec3> partTargetVelocities;
	std::vector<float> sincePartTarget;

	// The root's joint to the world while driven, and where it was made
	JPH::Ref<JPH::SixDOFConstraint> rootAnchor;
	JPH::RVec3 anchorOrigin = JPH::RVec3::sZero();

	// The root's target as last set, how it moved since the one before, and the simulation time since it was set
	bool hasRootTarget = false;
	JPH::RVec3 rootPosition = JPH::RVec3::sZero();
	JPH::Quat rootRotation = JPH::Quat::sIdentity();
	JPH::Vec3 rootLinearVelocity = JPH::Vec3::sZero();
	JPH::Vec3 rootAngularVelocity = JPH::Vec3::sZero();
	float sinceRootTarget = 0.0f;
};

OvPhysics::Entities::Ragdoll::Ragdoll(
	JPH::PhysicsSystem& p_system,
	const std::vector<Settings::RagdollPartSettings>& p_parts,
	const OvMaths::FVector3& p_linearVelocity,
	uint16_t p_objectLayer,
	uint32_t p_groupID,
	bool p_keepMasses
) : m_implementation(std::make_unique<Implementation>(p_system))
{
	if (p_parts.empty())
	{
		return;
	}

	JPH::Ref<JPH::Skeleton> skeleton = new JPH::Skeleton();
	JPH::Ref<JPH::RagdollSettings> settings = new JPH::RagdollSettings();
	settings->mSkeleton = skeleton;
	settings->mParts.resize(p_parts.size());

	// The pose the ragdoll is created in, for the parts that already touch to be kept from colliding
	std::vector<JPH::Mat44> jointMatrices(p_parts.size());

	for (size_t index = 0; index < p_parts.size(); ++index)
	{
		const auto& part = p_parts[index];

		if (part.parent >= static_cast<int32_t>(index))
		{
			OVLOG_WARNING("Ragdoll: a part must come after the part it hangs from");
			return;
		}

		skeleton->AddJoint("Part" + std::to_string(index), part.parent);

		JPH::Ref<JPH::Shape> shape = CreatePartShape(part);
		if (!shape)
		{
			OVLOG_WARNING("Ragdoll: a part's shape could not be made");
			return;
		}

		auto& body = settings->mParts[index];
		body.SetShape(shape);
		body.mPosition = Conversion::ToJoltVector3(part.position);
		body.mRotation = Conversion::ToJoltQuaternion(part.rotation);
		body.mMotionType = JPH::EMotionType::Dynamic;
		body.mMotionQuality = JPH::EMotionQuality::LinearCast;
		body.mObjectLayer = p_objectLayer;
		body.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
		body.mMassPropertiesOverride.mMass = std::max(part.mass, kMinimumMass);
		body.mFriction = kFriction;
		body.mRestitution = kRestitution;
		body.mLinearVelocity = Conversion::ToJoltVector3(p_linearVelocity);

		if (part.parent >= 0)
		{
			body.mToParent = CreatePartConstraint(part, p_parts[part.parent]);
		}

		jointMatrices[index] = JPH::Mat44::sRotationTranslation(body.mRotation, body.mPosition);
	}

	if (!p_keepMasses && !settings->Stabilize())
	{
		OVLOG_WARNING("Ragdoll: its masses could not be stabilized");
	}

	settings->DisableParentChildCollisions(jointMatrices.data());
	settings->CalculateBodyIndexToConstraintIndex();

	JPH::Ref<JPH::Ragdoll> ragdoll = settings->CreateRagdoll(p_groupID, 0, &m_implementation->system);
	if (!ragdoll)
	{
		OVLOG_WARNING("Ragdoll: no body left to make it");
		return;
	}

	ragdoll->AddToPhysicsSystem(JPH::EActivation::Activate);

	m_implementation->settings = settings;
	m_implementation->ragdoll = ragdoll;

	// Stabilized, the masses may not be the ones asked for
	m_implementation->masses.assign(p_parts.size(), 0.0f);

	for (size_t index = 0; index < p_parts.size(); ++index)
	{
		const JPH::BodyLockRead lock(p_system.GetBodyLockInterface(), ragdoll->GetBodyID(static_cast<int>(index)));
		if (lock.Succeeded() && lock.GetBody().IsDynamic())
		{
			const float inverseMass = lock.GetBody().GetMotionProperties()->GetInverseMass();
			m_implementation->masses[index] = inverseMass > 0.0f ? 1.0f / inverseMass : 0.0f;
		}
	}

	// Each part is below its parent, and below all that its parent hangs from
	m_implementation->partsBelow.assign(p_parts.size(), {});
	for (size_t index = 0; index < p_parts.size(); ++index)
	{
		for (int32_t above = p_parts[index].parent; above >= 0; above = p_parts[above].parent)
		{
			m_implementation->partsBelow[above].push_back(index);
		}
	}

	m_implementation->rangeShares.assign(p_parts.size(), 1.0f);
	m_implementation->strengths.assign(p_parts.size(), 1.0f);
	m_implementation->hasPartTarget.assign(p_parts.size(), 0);
	m_implementation->partTargets.assign(p_parts.size(), JPH::Quat::sIdentity());
	m_implementation->partTargetVelocities.assign(p_parts.size(), JPH::Vec3::sZero());
	m_implementation->sincePartTarget.assign(p_parts.size(), 0.0f);
}

OvPhysics::Entities::Ragdoll::~Ragdoll()
{
	if (m_implementation->ragdoll)
	{
		if (m_implementation->driven)
		{
			m_implementation->system.RemoveStepListener(m_implementation.get());
		}

		if (m_implementation->rootAnchor)
		{
			m_implementation->system.RemoveConstraint(m_implementation->rootAnchor);
		}

		m_implementation->ragdoll->RemoveFromPhysicsSystem();
	}
}

bool OvPhysics::Entities::Ragdoll::IsValid() const
{
	return m_implementation->ragdoll != nullptr;
}

size_t OvPhysics::Entities::Ragdoll::GetPartCount() const
{
	return IsValid() ? m_implementation->ragdoll->GetBodyCount() : 0;
}

float OvPhysics::Entities::Ragdoll::GetDrawnTime(float p_ahead) const
{
	return ClampAhead(p_ahead) - m_implementation->lastStep * m_implementation->letGo;
}

OvMaths::FVector3 OvPhysics::Entities::Ragdoll::GetPartPosition(size_t p_part, float p_time) const
{
	if (p_part >= GetPartCount())
	{
		return OvMaths::FVector3::Zero;
	}

	const auto bodyID = m_implementation->ragdoll->GetBodyID(static_cast<int>(p_part));
	const JPH::BodyInterface& bodies = m_implementation->system.GetBodyInterface();
	const JPH::RVec3 position = bodies.GetPosition(bodyID);
	const float time = m_implementation->ClampTime(p_time);

	if (time < 0.0f)
	{
		const JPH::RVec3 before = m_implementation->positionsBefore[p_part];
		return Conversion::ToOvVector3(position + (position - before) * (time / m_implementation->lastStep));
	}

	// The body's origin moves as its centre of mass does, and around it as the body turns
	return Conversion::ToOvVector3(time > 0.0f ? position + JPH::RVec3(bodies.GetPointVelocity(bodyID, position) * time) : position);
}

OvMaths::FQuaternion OvPhysics::Entities::Ragdoll::GetPartRotation(size_t p_part, float p_time) const
{
	if (p_part >= GetPartCount())
	{
		return OvMaths::FQuaternion::Identity;
	}

	return Conversion::ToOvQuaternion(m_implementation->GetJointedTurnAt(p_part, m_implementation->ClampTime(p_time)));
}

void OvPhysics::Entities::Ragdoll::AddImpulse(size_t p_part, const OvMaths::FVector3& p_impulse)
{
	if (p_part >= GetPartCount())
	{
		return;
	}

	const auto bodyID = m_implementation->ragdoll->GetBodyID(static_cast<int>(p_part));
	m_implementation->system.GetBodyInterface().AddImpulse(bodyID, Conversion::ToJoltVector3(p_impulse));
}

OvMaths::FVector3 OvPhysics::Entities::Ragdoll::GetPartLinearVelocity(size_t p_part) const
{
	if (p_part >= GetPartCount())
	{
		return OvMaths::FVector3::Zero;
	}

	const auto bodyID = m_implementation->ragdoll->GetBodyID(static_cast<int>(p_part));
	return Conversion::ToOvVector3(m_implementation->system.GetBodyInterface().GetLinearVelocity(bodyID));
}

OvMaths::FVector3 OvPhysics::Entities::Ragdoll::GetPartAngularVelocity(size_t p_part) const
{
	if (p_part >= GetPartCount())
	{
		return OvMaths::FVector3::Zero;
	}

	const auto bodyID = m_implementation->ragdoll->GetBodyID(static_cast<int>(p_part));
	return Conversion::ToOvVector3(m_implementation->system.GetBodyInterface().GetAngularVelocity(bodyID));
}

OvMaths::FVector3 OvPhysics::Entities::Ragdoll::GetCenterOfMass() const
{
	JPH::RVec3 sum = JPH::RVec3::sZero();
	float total = 0.0f;

	for (size_t part = 0; part < GetPartCount(); ++part)
	{
		const JPH::BodyLockRead lock(m_implementation->system.GetBodyLockInterface(), m_implementation->ragdoll->GetBodyID(static_cast<int>(part)));
		if (!lock.Succeeded() || !lock.GetBody().IsDynamic())
		{
			continue;
		}

		const JPH::Body& body = lock.GetBody();
		const float inverseMass = body.GetMotionProperties()->GetInverseMass();
		const float mass = inverseMass > 0.0f ? 1.0f / inverseMass : 0.0f;
		sum += body.GetCenterOfMassPosition() * mass;
		total += mass;
	}

	return total > 0.0f ? Conversion::ToOvVector3(sum / total) : OvMaths::FVector3::Zero;
}

float OvPhysics::Entities::Ragdoll::GetMass() const
{
	float total = 0.0f;

	for (size_t part = 0; part < GetPartCount(); ++part)
	{
		const JPH::BodyLockRead lock(m_implementation->system.GetBodyLockInterface(), m_implementation->ragdoll->GetBodyID(static_cast<int>(part)));
		if (lock.Succeeded() && lock.GetBody().IsDynamic())
		{
			const float inverseMass = lock.GetBody().GetMotionProperties()->GetInverseMass();
			total += inverseMass > 0.0f ? 1.0f / inverseMass : 0.0f;
		}
	}

	return total;
}

void OvPhysics::Entities::Ragdoll::SetPartLoads(size_t p_part, const std::vector<Settings::RagdollLoad>& p_loads)
{
	if (p_part >= GetPartCount())
	{
		return;
	}

	auto& implementation = *m_implementation;
	const JPH::BodyCreationSettings& made = implementation.settings->mParts[p_part];
	const Bulk bare{ made.GetMassProperties(), made.GetShape()->GetCenterOfMass() };
	const Bulk whole = AddLoads(bare, p_loads);

	const JPH::BodyID bodyID = implementation.ragdoll->GetBodyID(static_cast<int>(p_part));
	JPH::BodyInterface& bodies = implementation.system.GetBodyInterface();
	const JPH::Vec3 moved = whole.center - bodies.GetShape(bodyID)->GetCenterOfMass();

	// The velocity is the centre of mass's, which goes elsewhere in the part: no point of the part goes faster for it
	const JPH::Vec3 velocity = bodies.GetPointVelocity(bodyID, bodies.GetWorldTransform(bodyID) * whole.center);
	const JPH::Shape* shape = p_loads.empty() ? made.GetShape() : new JPH::OffsetCenterOfMassShape(made.GetShape(), whole.center - bare.center);
	bodies.SetShape(bodyID, shape, false, JPH::EActivation::DontActivate);
	bodies.SetLinearVelocity(bodyID, velocity);

	{
		const JPH::BodyLockWrite lock(implementation.system.GetBodyLockInterface(), bodyID);
		if (lock.Succeeded())
		{
			lock.GetBody().GetMotionProperties()->SetMassProperties(JPH::EAllowedDOFs::All, whole.mass);
		}
	}

	// The joints know their points by the centres of mass
	for (size_t constraint = 0; constraint < implementation.ragdoll->GetConstraintCount(); ++constraint)
	{
		implementation.ragdoll->GetConstraint(static_cast<int>(constraint))->NotifyShapeChanged(bodyID, moved);
	}

	if (implementation.rootAnchor)
	{
		implementation.rootAnchor->NotifyShapeChanged(bodyID, moved);
	}

	implementation.masses[p_part] = whole.mass.mMass;
	implementation.ragdoll->Activate();
}

void OvPhysics::Entities::Ragdoll::SetPartLayer(size_t p_part, uint16_t p_layer)
{
	const uint16_t layer = std::min(p_layer, static_cast<uint16_t>(Settings::PhysicsSettings::kLayerCount - 1));

	if (p_part < GetPartCount() && GetPartLayer(p_part) != layer)
	{
		// Asleep, it would keep resting on what it now goes through
		m_implementation->system.GetBodyInterface().SetObjectLayer(m_implementation->ragdoll->GetBodyID(static_cast<int>(p_part)), layer);
		m_implementation->ragdoll->Activate();
	}
}

uint16_t OvPhysics::Entities::Ragdoll::GetPartLayer(size_t p_part) const
{
	return p_part < GetPartCount() ?
		m_implementation->system.GetBodyInterface().GetObjectLayer(m_implementation->ragdoll->GetBodyID(static_cast<int>(p_part))) :
		uint16_t{ 0 };
}

void OvPhysics::Entities::Ragdoll::SetPartRange(size_t p_part, float p_share)
{
	auto& implementation = *m_implementation;

	// A share that is not a number is taken as the whole
	const float share = std::isfinite(p_share) ? std::clamp(p_share, 0.0f, 1.0f) : 1.0f;
	const int constraintIndex = p_part < GetPartCount() ? implementation.settings->GetConstraintIndexForBodyIndex(static_cast<int>(p_part)) : -1;

	if (constraintIndex < 0 || implementation.rangeShares[p_part] == share)
	{
		return;
	}

	const auto& range = static_cast<const JPH::SwingTwistConstraintSettings&>(*implementation.settings->mParts[p_part].mToParent);
	auto* joint = static_cast<JPH::SwingTwistConstraint*>(implementation.ragdoll->GetConstraint(constraintIndex));

	implementation.rangeShares[p_part] = share;
	joint->SetNormalHalfConeAngle(range.mNormalHalfConeAngle * share);
	joint->SetPlaneHalfConeAngle(range.mPlaneHalfConeAngle * share);
	joint->SetTwistMinAngle(range.mTwistMinAngle * share);
	joint->SetTwistMaxAngle(range.mTwistMaxAngle * share);

	// Asleep, it would stay past the end of what is left
	implementation.ragdoll->Activate();
}

float OvPhysics::Entities::Ragdoll::GetPartRange(size_t p_part) const
{
	return p_part < m_implementation->rangeShares.size() ? m_implementation->rangeShares[p_part] : 1.0f;
}

void OvPhysics::Entities::Ragdoll::SetIterations(uint32_t p_velocity, uint32_t p_position)
{
	m_implementation->velocityIterations = std::min(p_velocity, kMostIterations);
	m_implementation->positionIterations = std::min(p_position, kMostIterations);
	m_implementation->ApplyIterations();
}

void OvPhysics::Entities::Ragdoll::SetDriven(bool p_driven)
{
	auto& implementation = *m_implementation;

	if (!IsValid() || implementation.driven == p_driven)
	{
		return;
	}

	implementation.driven = p_driven;

	// The first targets after this hold still: no velocity is made up from targets set long ago
	implementation.hasRootTarget = false;
	implementation.rootLinearVelocity = JPH::Vec3::sZero();
	implementation.rootAngularVelocity = JPH::Vec3::sZero();
	implementation.sinceRootTarget = 0.0f;
	implementation.lastStep = 0.0f;
	implementation.letGo = 0.0f;
	std::fill(implementation.hasPartTarget.begin(), implementation.hasPartTarget.end(), uint8_t{ 0 });
	std::fill(implementation.partTargetVelocities.begin(), implementation.partTargetVelocities.end(), JPH::Vec3::sZero());
	std::fill(implementation.sincePartTarget.begin(), implementation.sincePartTarget.end(), 0.0f);

	const JPH::BodyID root = implementation.ragdoll->GetBodyID(0);

	if (p_driven)
	{
		implementation.system.AddStepListener(&implementation);

		// The root's joint to the world: free on every axis, its motors alone pulling the root
		JPH::SixDOFConstraintSettings anchor;
		anchor.mSpace = JPH::EConstraintSpace::WorldSpace;
		anchor.mPosition1 = anchor.mPosition2 = implementation.system.GetBodyInterface().GetPosition(root);
		implementation.anchorOrigin = anchor.mPosition1;
		implementation.rootAnchor = static_cast<JPH::SixDOFConstraint*>(implementation.system.GetBodyInterface().CreateConstraint(&anchor, JPH::BodyID(), root));

		if (implementation.rootAnchor)
		{
			implementation.system.AddConstraint(implementation.rootAnchor);

			// Until a target is set, it holds the root where it stands
			implementation.rootAnchor->SetTargetOrientationBS(implementation.system.GetBodyInterface().GetRotation(root));
		}
	}
	else
	{
		implementation.system.RemoveStepListener(&implementation);

		if (implementation.rootAnchor)
		{
			implementation.system.RemoveConstraint(implementation.rootAnchor);
			implementation.rootAnchor = nullptr;
		}
	}

	// A sleeping body would not follow its target
	for (size_t part = 0; part < GetPartCount(); ++part)
	{
		const JPH::BodyLockWrite lock(implementation.system.GetBodyLockInterface(), implementation.ragdoll->GetBodyID(static_cast<int>(part)));
		if (lock.Succeeded())
		{
			lock.GetBody().SetAllowSleeping(!p_driven);
		}
	}

	implementation.ApplyIterations();

	for (size_t part = 0; part < GetPartCount(); ++part)
	{
		implementation.ApplyMotor(part);
	}

	implementation.ApplyRootMotor();
	implementation.ragdoll->Activate();
}

bool OvPhysics::Entities::Ragdoll::IsDriven() const
{
	return m_implementation->driven;
}

void OvPhysics::Entities::Ragdoll::SetPartStrength(size_t p_part, float p_strength)
{
	auto& implementation = *m_implementation;

	if (p_part >= implementation.strengths.size() || !IsValid())
	{
		return;
	}

	// A strength that is not a number is taken as none
	const float strength = std::isfinite(p_strength) ? std::clamp(p_strength, 0.0f, 1.0f) : 0.0f;

	if (implementation.strengths[p_part] != strength)
	{
		implementation.strengths[p_part] = strength;
		implementation.ApplyMotor(p_part);
	}
}

float OvPhysics::Entities::Ragdoll::GetPartStrength(size_t p_part) const
{
	return p_part < m_implementation->strengths.size() ? m_implementation->strengths[p_part] : 0.0f;
}

void OvPhysics::Entities::Ragdoll::SetRootStrength(float p_strength)
{
	const float strength = std::isfinite(p_strength) ? std::clamp(p_strength, 0.0f, 1.0f) : 0.0f;

	if (m_implementation->rootStrength != strength)
	{
		m_implementation->rootStrength = strength;
		m_implementation->ApplyRootMotor();
	}
}

float OvPhysics::Entities::Ragdoll::GetRootStrength() const
{
	return m_implementation->rootStrength;
}

void OvPhysics::Entities::Ragdoll::SetJointLoad(float p_load)
{
	// Each driven step sets the springs again: they are made for this load from the next one on
	m_implementation->jointLoad = std::isfinite(p_load) ? std::max(p_load, 1.0f) : 1.0f;
}

float OvPhysics::Entities::Ragdoll::GetJointLoad() const
{
	return m_implementation->jointLoad;
}

void OvPhysics::Entities::Ragdoll::SetPartTarget(size_t p_part, const OvMaths::FQuaternion& p_rotation, float p_ahead)
{
	const int constraintIndex = p_part < GetPartCount() ? m_implementation->settings->GetConstraintIndexForBodyIndex(static_cast<int>(p_part)) : -1;
	if (constraintIndex < 0)
	{
		return;
	}

	JPH::Quat rotation = Conversion::ToJoltQuaternion(p_rotation);
	if (rotation.IsNaN() || rotation.LengthSq() <= 0.0f)
	{
		return;
	}

	rotation = rotation.Normalized();

	// Measured over the simulation time between two targets, as the root's
	auto& implementation = *m_implementation;
	const float ahead = ClampAhead(p_ahead);
	const float between = implementation.sincePartTarget[p_part] + ahead;
	JPH::Vec3 velocity = implementation.partTargetVelocities[p_part];

	if (!implementation.hasPartTarget[p_part])
	{
		velocity = JPH::Vec3::sZero();
	}
	else if (between > 0.0f)
	{
		velocity = RotationVector(rotation * implementation.partTargets[p_part].Conjugated()) / between;
		if (velocity.Length() > kMaxTargetTurnRate)
		{
			velocity = JPH::Vec3::sZero();
		}
	}

	// The time since the target is the simulation's past the target's: ahead of it, the time starts behind
	implementation.partTargets[p_part] = rotation;
	implementation.partTargetVelocities[p_part] = velocity;
	implementation.sincePartTarget[p_part] = -ahead;
	implementation.hasPartTarget[p_part] = 1;

	static_cast<JPH::SwingTwistConstraint*>(implementation.ragdoll->GetConstraint(constraintIndex))->SetTargetOrientationBS(rotation);
}

void OvPhysics::Entities::Ragdoll::SetRootTarget(const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation, float p_ahead)
{
	auto& implementation = *m_implementation;

	const JPH::RVec3 position = Conversion::ToJoltVector3(p_position);
	JPH::Quat rotation = Conversion::ToJoltQuaternion(p_rotation);

	if (!IsValid() || position.IsNaN() || rotation.IsNaN() || rotation.LengthSq() <= 0.0f)
	{
		return;
	}

	rotation = rotation.Normalized();

	// The target's velocity is measured over the simulation time between two targets: none passed, it keeps the last
	const float ahead = ClampAhead(p_ahead);
	const float between = implementation.sinceRootTarget + ahead;

	if (implementation.hasRootTarget && between > 0.0f)
	{
		const float elapsed = between;
		implementation.rootLinearVelocity = JPH::Vec3(position - implementation.rootPosition) / elapsed;
		implementation.rootAngularVelocity = RotationVector(rotation * implementation.rootRotation.Conjugated()) / elapsed;

		if (implementation.rootLinearVelocity.Length() > kMaxTargetSpeed || implementation.rootAngularVelocity.Length() > kMaxTargetTurnRate)
		{
			implementation.rootLinearVelocity = JPH::Vec3::sZero();
			implementation.rootAngularVelocity = JPH::Vec3::sZero();
		}
	}
	else if (!implementation.hasRootTarget)
	{
		implementation.rootLinearVelocity = JPH::Vec3::sZero();
		implementation.rootAngularVelocity = JPH::Vec3::sZero();
	}

	implementation.rootPosition = position;
	implementation.rootRotation = rotation;
	implementation.sinceRootTarget = -ahead;
	implementation.hasRootTarget = true;
}

OvMaths::FVector3 OvPhysics::Entities::Ragdoll::GetRootOffset() const
{
	const auto& implementation = *m_implementation;

	if (!IsValid() || !implementation.hasRootTarget)
	{
		return OvMaths::FVector3::Zero;
	}

	JPH::RVec3 targetPosition;
	JPH::Quat targetRotation;
	implementation.GetRootTargetAt(implementation.sinceRootTarget, targetPosition, targetRotation);

	const JPH::RVec3 position = implementation.system.GetBodyInterface().GetPosition(implementation.ragdoll->GetBodyID(0));
	return Conversion::ToOvVector3(position - targetPosition);
}
