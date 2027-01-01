/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/Shape/OffsetCenterOfMassShape.h>

#include <OvDebug/Assertion.h>
#include <OvDebug/Logger.h>
#include <OvPhysics/Entities/PhysicalObject.h>
#include <OvPhysics/Settings/PhysicsSettings.h>
#include <OvPhysics/Tools/Conversion.h>

using namespace OvPhysics::Tools;
using namespace OvPhysics::Settings;

OvTools::Eventing::Event<OvPhysics::Entities::PhysicalObject&>	OvPhysics::Entities::PhysicalObject::CreatedEvent;
OvTools::Eventing::Event<OvPhysics::Entities::PhysicalObject&>	OvPhysics::Entities::PhysicalObject::DestroyedEvent;


namespace
{
	constexpr float kMinimumMass = 0.0000001f;

	// Half of the least a part of a mass measures along an axis, as a share of how far the parts of the body are from its
	// center of mass, then in metres. A body whose masses are all on a line would oppose nothing to a turn about it, and
	// next to nothing is lost in the rounding of the rest
	constexpr float kLeastShare = 0.02f;
	constexpr float kLeastHalfExtent = 0.001f;

	/**
	* Where the center of mass of parts is, in a body of a scale
	*/
	JPH::Vec3 FindCenter(const std::vector<MassPart>& p_parts, const OvMaths::FVector3& p_scale)
	{
		JPH::Vec3 moment = JPH::Vec3::sZero();
		float mass = 0.0f;

		for (const MassPart& part : p_parts)
		{
			moment += part.mass * Conversion::ToJoltVector3(part.position * p_scale);
			mass += part.mass;
		}

		return moment / mass;
	}

	/**
	* What parts weigh together, and how hard they are to turn about their center, in a body of a shape and a scale
	*/
	JPH::MassProperties AddParts(const std::vector<MassPart>& p_parts, const JPH::Shape& p_shape, const OvMaths::FVector3& p_scale)
	{
		const JPH::Vec3 center = FindCenter(p_parts, p_scale);
		float furthest = 0.0f;

		for (const MassPart& part : p_parts)
		{
			furthest = std::max(furthest, (Conversion::ToJoltVector3(part.position * p_scale) - center).Length());
		}

		const JPH::Vec3 least = JPH::Vec3::sReplicate(std::max(kLeastHalfExtent, kLeastShare * furthest));
		JPH::MassProperties whole;
		whole.mMass = 0.0f;
		whole.mInertia = JPH::Mat44::sZero();

		for (const MassPart& part : p_parts)
		{
			JPH::MassProperties spread;

			if (part.halfExtents)
			{
				spread.SetMassAndInertiaOfSolidBox(2.0f * JPH::Vec3::sMax(Conversion::ToJoltVector3(*part.halfExtents * p_scale).Abs(), least), 1.0f);
			}
			else
			{
				spread = p_shape.GetMassProperties();
			}

			spread.ScaleToMass(part.mass);
			spread.Translate(Conversion::ToJoltVector3(part.position * p_scale) - center);
			whole.mMass += spread.mMass;
			whole.mInertia += spread.mInertia;
		}

		whole.mInertia.SetColumn4(3, JPH::Vec4(0.0f, 0.0f, 0.0f, 1.0f));
		return whole;
	}

	/**
	* The shape a body was given, without the center of mass its parts gave it
	*/
	const JPH::Shape* GetBareShape(const JPH::Body& p_body)
	{
		const JPH::Shape* shape = p_body.GetShape();

		return shape->GetSubType() == JPH::EShapeSubType::OffsetCenterOfMass ?
			static_cast<const JPH::OffsetCenterOfMassShape*>(shape)->GetInnerShape() :
			shape;
	}

	bool IsZero(const OvMaths::FVector3& p_vector)
	{
		return p_vector.x == 0.0f && p_vector.y == 0.0f && p_vector.z == 0.0f;
	}

	JPH::EMotionQuality ToMotionQuality(OvPhysics::Entities::PhysicalObject::ECollisionDetectionMode p_mode)
	{
		switch (p_mode)
		{
		case OvPhysics::Entities::PhysicalObject::ECollisionDetectionMode::CONTINUOUS:
			return JPH::EMotionQuality::LinearCast;
		default:
			return JPH::EMotionQuality::Discrete;
		}
	}

	JPH::EAllowedDOFs ToAllowedDOFs(const OvMaths::FVector3& p_linearFactor, const OvMaths::FVector3& p_angularFactor)
	{
		JPH::EAllowedDOFs result = JPH::EAllowedDOFs::None;

		if (p_linearFactor.x != 0.0f)
		{
			result |= JPH::EAllowedDOFs::TranslationX;
		}

		if (p_linearFactor.y != 0.0f)
		{
			result |= JPH::EAllowedDOFs::TranslationY;
		}

		if (p_linearFactor.z != 0.0f)
		{
			result |= JPH::EAllowedDOFs::TranslationZ;
		}

		if (p_angularFactor.x != 0.0f)
		{
			result |= JPH::EAllowedDOFs::RotationX;
		}

		if (p_angularFactor.y != 0.0f)
		{
			result |= JPH::EAllowedDOFs::RotationY;
		}

		if (p_angularFactor.z != 0.0f)
		{
			result |= JPH::EAllowedDOFs::RotationZ;
		}

		return result;
	}

	bool IsSamePose(const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation, const OvMaths::FVector3& p_otherPosition, const OvMaths::FQuaternion& p_otherRotation)
	{
		return
			p_position.x == p_otherPosition.x && p_position.y == p_otherPosition.y && p_position.z == p_otherPosition.z &&
			p_rotation.x == p_otherRotation.x && p_rotation.y == p_otherRotation.y && p_rotation.z == p_otherRotation.z && p_rotation.w == p_otherRotation.w;
	}
}

OvPhysics::Entities::PhysicalObject::PhysicalObject() :
	m_transform(new OvMaths::FTransform()),
	m_internalTransform(true)
{
	CollisionStartEvent += [this](OvPhysics::Entities::PhysicalObject& otherPhysicalObject)
	{
		UpdateBodyTransform();
	};
}

OvPhysics::Entities::PhysicalObject::PhysicalObject(OvMaths::FTransform& p_transform) :
	m_transform(&p_transform),
	m_internalTransform(false)
{

}

OvPhysics::Entities::PhysicalObject::~PhysicalObject()
{
	for (PhysicalObject* other : m_ignored)
	{
		std::erase(other->m_ignored, this);
	}

	DestroyBody();
	PhysicalObject::DestroyedEvent.Invoke(*this);

	if (m_internalTransform)
		delete m_transform;
}

void OvPhysics::Entities::PhysicalObject::Init()
{
	PhysicalObject::CreatedEvent.Invoke(*this);
	CreateBody({});
}

void OvPhysics::Entities::PhysicalObject::AddForce(const OvMaths::FVector3& p_force)
{
	if (m_body->IsDynamic())
	{
		m_body->AddForce(Conversion::ToJoltVector3(p_force));

		// A sleeping body would keep the force without moving
		if (!IsZero(p_force))
		{
			WakeUp();
		}
	}
}

void OvPhysics::Entities::PhysicalObject::AddImpulse(const OvMaths::FVector3& p_impulse)
{
	if (m_body->IsDynamic())
	{
		m_body->AddImpulse(Conversion::ToJoltVector3(p_impulse));

		if (!IsZero(p_impulse))
		{
			WakeUp();
		}
	}
}

void OvPhysics::Entities::PhysicalObject::AddForceAtPoint(const OvMaths::FVector3& p_force, const OvMaths::FVector3& p_point)
{
	if (m_body->IsDynamic())
	{
		m_body->AddForce(Conversion::ToJoltVector3(p_force), Conversion::ToJoltVector3(p_point));

		if (!IsZero(p_force))
		{
			WakeUp();
		}
	}
}

void OvPhysics::Entities::PhysicalObject::AddImpulseAtPoint(const OvMaths::FVector3& p_impulse, const OvMaths::FVector3& p_point)
{
	if (m_body->IsDynamic())
	{
		m_body->AddImpulse(Conversion::ToJoltVector3(p_impulse), Conversion::ToJoltVector3(p_point));

		if (!IsZero(p_impulse))
		{
			WakeUp();
		}
	}
}

void OvPhysics::Entities::PhysicalObject::AddTorque(const OvMaths::FVector3& p_torque)
{
	if (m_body->IsDynamic())
	{
		m_body->AddTorque(Conversion::ToJoltVector3(p_torque));

		if (!IsZero(p_torque))
		{
			WakeUp();
		}
	}
}

void OvPhysics::Entities::PhysicalObject::AddAngularImpulse(const OvMaths::FVector3& p_impulse)
{
	if (m_body->IsDynamic())
	{
		m_body->AddAngularImpulse(Conversion::ToJoltVector3(p_impulse));

		if (!IsZero(p_impulse))
		{
			WakeUp();
		}
	}
}

OvMaths::FVector3 OvPhysics::Entities::PhysicalObject::GetTorqueFor(const OvMaths::FVector3& p_angularAcceleration) const
{
	if (!m_body->IsDynamic())
	{
		return OvMaths::FVector3::Zero;
	}

	const JPH::Vec3 free
	{
		m_angularFactor.x != 0.0f ? 1.0f : 0.0f,
		m_angularFactor.y != 0.0f ? 1.0f : 0.0f,
		m_angularFactor.z != 0.0f ? 1.0f : 0.0f
	};

	// The inverse of the inertia has nothing along a locked axis. A 1 there leaves the others as they are, and lets it be
	// inverted
	const JPH::Mat44 inverseInertia = m_body->GetInverseInertia() + JPH::Mat44::sScale(JPH::Vec3::sReplicate(1.0f) - free);
	const JPH::Vec3 acceleration = Conversion::ToJoltVector3(p_angularAcceleration) * free;

	return Conversion::ToOvVector3(inverseInertia.Inversed3x3().Multiply3x3(acceleration));
}

void OvPhysics::Entities::PhysicalObject::ClearForces()
{
	if (m_body->IsDynamic())
	{
		m_body->ResetForce();
		m_body->ResetTorque();
	}
}

float OvPhysics::Entities::PhysicalObject::GetMass() const
{
	return m_mass;
}

OvMaths::FVector3 OvPhysics::Entities::PhysicalObject::GetCenterOfMass() const
{
	const JPH::Vec3 center = m_massParts.empty() ?
		GetBareShape(*m_body)->GetCenterOfMass() :
		FindCenter(m_massParts, m_transform->GetWorldScale());
	const OvMaths::FQuaternion rotation = IsCharacter() ? OvMaths::FQuaternion::Identity : m_transform->GetWorldRotation();

	return m_transform->GetWorldPosition() + OvMaths::FQuaternion::RotatePoint(Conversion::ToOvVector3(center), rotation);
}

const OvPhysics::Entities::PhysicalObject::ECollisionDetectionMode& OvPhysics::Entities::PhysicalObject::GetCollisionDetectionMode() const
{
	return m_collisionMode;
}

float OvPhysics::Entities::PhysicalObject::GetBounciness() const
{
	return m_body->GetRestitution();
}

float OvPhysics::Entities::PhysicalObject::GetFriction() const
{
	return m_body->GetFriction();
}

OvMaths::FVector3 OvPhysics::Entities::PhysicalObject::GetLinearVelocity() const
{
	return Conversion::ToOvVector3(m_body->GetLinearVelocity());
}

OvMaths::FVector3 OvPhysics::Entities::PhysicalObject::GetAngularVelocity() const
{
	return Conversion::ToOvVector3(m_body->GetAngularVelocity());
}

OvMaths::FVector3 OvPhysics::Entities::PhysicalObject::GetLinearFactor() const
{
	return m_linearFactor;
}

OvMaths::FVector3 OvPhysics::Entities::PhysicalObject::GetAngularFactor() const
{
	return m_angularFactor;
}

bool OvPhysics::Entities::PhysicalObject::IsTrigger() const
{
	return m_trigger;
}

bool OvPhysics::Entities::PhysicalObject::IsKinematic() const
{
	return m_kinematic || IsCharacter();
}

bool OvPhysics::Entities::PhysicalObject::IsStatic() const
{
	return !IsCharacter() && (m_static || MustBeStatic());
}

bool OvPhysics::Entities::PhysicalObject::IsCharacter() const
{
	return false;
}

bool OvPhysics::Entities::PhysicalObject::IsDebris() const
{
	return m_debris && !IsCharacter();
}

void OvPhysics::Entities::PhysicalObject::SetInterpolated(bool p_interpolated)
{
	if (p_interpolated != m_interpolated)
	{
		m_interpolated = p_interpolated;
		m_hasPhysicsPose = false;
	}
}

bool OvPhysics::Entities::PhysicalObject::IsInterpolated() const
{
	return m_interpolated;
}

void OvPhysics::Entities::PhysicalObject::RecordPhysicsPose(const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation)
{
	m_previousPhysicsPosition = m_hasPhysicsPose ? m_physicsPosition : p_position;
	m_previousPhysicsRotation = m_hasPhysicsPose ? m_physicsRotation : p_rotation;
	m_physicsPosition = p_position;
	m_physicsRotation = p_rotation;
	m_hasPhysicsPose = true;
}

void OvPhysics::Entities::PhysicalObject::KeepLastStepOf(int p_stepCount)
{
	if (m_interpolated && m_hasPhysicsPose && p_stepCount > 1)
	{
		// The steps are taken as even over the update: exact at a steady speed, within a hair of it otherwise
		const float share = static_cast<float>(p_stepCount - 1) / static_cast<float>(p_stepCount);
		m_previousPhysicsPosition = OvMaths::FVector3::Lerp(m_previousPhysicsPosition, m_physicsPosition, share);
		m_previousPhysicsRotation = OvMaths::FQuaternion::Normalize(OvMaths::FQuaternion::Slerp(m_previousPhysicsRotation, m_physicsRotation, share));
	}
}

void OvPhysics::Entities::PhysicalObject::ResetPhysicsPose(const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation)
{
	m_previousPhysicsPosition = m_physicsPosition = p_position;
	m_previousPhysicsRotation = m_physicsRotation = p_rotation;
	m_hasPhysicsPose = m_interpolated;
}

bool OvPhysics::Entities::PhysicalObject::MustBeStatic() const
{
	return false;
}

OvMaths::FTransform& OvPhysics::Entities::PhysicalObject::GetTransform()
{
	return *m_transform;
}

void OvPhysics::Entities::PhysicalObject::SetMass(float p_mass)
{
	m_mass = p_mass;
	m_massParts.clear();
	RecreateBody();
}

void OvPhysics::Entities::PhysicalObject::SetMassParts(const std::vector<Settings::MassPart>& p_parts)
{
	if (IsCharacter())
	{
		return;
	}

	const JPH::RefConst<JPH::Shape> bare = GetBareShape(*m_body);
	JPH::MassProperties mass = bare->GetMassProperties();
	JPH::Vec3 center = bare->GetCenterOfMass();

	if (p_parts.empty())
	{
		mass.ScaleToMass(std::max(kMinimumMass, m_mass));
	}
	else
	{
		mass = AddParts(p_parts, *bare, m_previousScale);
		center = FindCenter(p_parts, m_previousScale);
		m_mass = mass.mMass;
	}

	m_massParts = p_parts;

	// A static body has no mass: it is made with its parts once it moves
	if (m_body->IsStatic())
	{
		return;
	}

	// The velocity is that of the center of mass, which goes elsewhere: no point of the body goes faster for it
	const JPH::Vec3 velocity = m_body->GetPointVelocity(m_body->GetWorldTransform() * center);

	m_bodyInterface->SetShape(
		m_body->GetID(),
		p_parts.empty() ? bare.GetPtr() : new JPH::OffsetCenterOfMassShape(bare, center - bare->GetCenterOfMass()),
		false,
		JPH::EActivation::DontActivate
	);

	m_body->GetMotionProperties()->SetMassProperties(m_body->GetMotionProperties()->GetAllowedDOFs(), mass);

	if (m_body->IsDynamic())
	{
		m_body->SetLinearVelocity(velocity);
	}

	WakeUp();
}

void OvPhysics::Entities::PhysicalObject::SetCollisionDetectionMode(ECollisionDetectionMode p_mode)
{
	m_collisionMode = p_mode;
	m_bodyInterface->SetMotionQuality(m_body->GetID(), ToMotionQuality(m_collisionMode));
}

void OvPhysics::Entities::PhysicalObject::SetBounciness(float p_bounciness)
{
	m_body->SetRestitution(p_bounciness);
}

void OvPhysics::Entities::PhysicalObject::SetFriction(float p_friction)
{
	m_body->SetFriction(p_friction);
}

void OvPhysics::Entities::PhysicalObject::SetLinearVelocity(const OvMaths::FVector3 & p_linearVelocity)
{
	if (m_body->IsDynamic())
	{
		m_body->SetLinearVelocityClamped(Conversion::ToJoltVector3(p_linearVelocity));

		if (!IsZero(p_linearVelocity))
		{
			WakeUp();
		}
	}
}

void OvPhysics::Entities::PhysicalObject::SetAngularVelocity(const OvMaths::FVector3 & p_angularVelocity)
{
	if (m_body->IsDynamic())
	{
		m_body->SetAngularVelocityClamped(Conversion::ToJoltVector3(p_angularVelocity));

		if (!IsZero(p_angularVelocity))
		{
			WakeUp();
		}
	}
}

void OvPhysics::Entities::PhysicalObject::SetLinearFactor(const OvMaths::FVector3 & p_linearFactor)
{
	m_linearFactor = p_linearFactor;
	RecreateBody();
}

void OvPhysics::Entities::PhysicalObject::SetAngularFactor(const OvMaths::FVector3 & p_angularFactor)
{
	m_angularFactor = p_angularFactor;
	RecreateBody();
}

void OvPhysics::Entities::PhysicalObject::SetTrigger(bool p_trigger)
{
	// A character controller is never a trigger
	const bool trigger = p_trigger && !IsCharacter();

	if (trigger != m_trigger)
	{
		m_trigger = trigger;
		m_body->SetIsSensor(m_trigger);

		// What rests on it would stay there once it is a trigger, and what is inside it would stay inside once it is not
		WakeNeighbours();
	}
}

void OvPhysics::Entities::PhysicalObject::SetKinematic(bool p_kinematic)
{
	// A character controller's body is always kinematic, and its velocity is its own
	if (IsCharacter())
	{
		return;
	}

	m_kinematic = p_kinematic;

	if (m_kinematic)
	{
		ClearForces();
		SetLinearVelocity(OvMaths::FVector3::Zero);
		SetAngularVelocity(OvMaths::FVector3::Zero);
	}

	RecreateBody();
}

void OvPhysics::Entities::PhysicalObject::SetStatic(bool p_static)
{
	if (m_static != p_static && !IsCharacter())
	{
		m_static = p_static;
		RecreateBody();
	}
}

void OvPhysics::Entities::PhysicalObject::SetDebris(bool p_debris)
{
	if (m_debris != p_debris && !IsCharacter())
	{
		m_debris = p_debris;

		// Its contacts were made under the former rules: a body made again keeps none of them
		RecreateBody();
	}
}

void OvPhysics::Entities::PhysicalObject::SetLayer(uint16_t p_layer)
{
	m_layer = std::min(p_layer, static_cast<uint16_t>(Settings::PhysicsSettings::kLayerCount - 1));

	if (m_body)
	{
		m_bodyInterface->SetObjectLayer(m_body->GetID(), m_layer);

		// A sleeping body would keep resting on what it now goes through, and what rests on it as well
		WakeNeighbours();
	}
}

uint16_t OvPhysics::Entities::PhysicalObject::GetLayer() const
{
	return m_layer;
}

void OvPhysics::Entities::PhysicalObject::SetIgnored(PhysicalObject& p_other, bool p_ignored)
{
	if (&p_other == this || IsIgnoring(p_other) == p_ignored)
	{
		return;
	}

	if (p_ignored)
	{
		m_ignored.push_back(&p_other);
		p_other.m_ignored.push_back(this);
	}
	else
	{
		std::erase(m_ignored, &p_other);
		std::erase(p_other.m_ignored, this);
	}

	// Two bodies that do not move from each other keep the contacts they had, or had not, and two at rest sleep on
	for (PhysicalObject* object : { this, &p_other })
	{
		if (object->m_body)
		{
			object->m_bodyInterface->InvalidateContactCache(object->m_body->GetID());
			object->WakeNeighbours();
		}
	}
}

bool OvPhysics::Entities::PhysicalObject::IsIgnoring(const PhysicalObject& p_other) const
{
	return std::find(m_ignored.begin(), m_ignored.end(), &p_other) != m_ignored.end();
}

void OvPhysics::Entities::PhysicalObject::WakeUp()
{
	if (m_body && !m_body->IsStatic() && m_bodyInterface->IsAdded(m_body->GetID()))
	{
		m_bodyInterface->ActivateBody(m_body->GetID());
	}
}

bool OvPhysics::Entities::PhysicalObject::IsSleeping() const
{
	return m_body && !m_body->IsStatic() && !IsCharacter() && m_bodyInterface->IsAdded(m_body->GetID()) &&
		!m_bodyInterface->IsActive(m_body->GetID());
}

bool OvPhysics::Entities::PhysicalObject::IsAtRest() const
{
	return m_body && m_bodyInterface->IsAdded(m_body->GetID()) && !m_bodyInterface->IsActive(m_body->GetID());
}

void OvPhysics::Entities::PhysicalObject::WakeNeighbours()
{
	if (!m_body || !m_bodyInterface->IsAdded(m_body->GetID()))
	{
		return;
	}

	// A margin covers the bodies resting on it, whose shapes stop a contact distance short of its own
	constexpr float kMargin = 0.05f;

	JPH::AABox bounds = m_body->GetWorldSpaceBounds();
	bounds.ExpandBy(JPH::Vec3::sReplicate(kMargin));
	m_bodyInterface->ActivateBodiesInAABox(bounds, JPH::BroadPhaseLayerFilter(), JPH::ObjectLayerFilter());
}

void OvPhysics::Entities::PhysicalObject::SetEnabled(bool p_enabled)
{
	m_enabled = p_enabled;

	if (!m_enabled)
		Unconsider();
	else
		Consider();
}

bool OvPhysics::Entities::PhysicalObject::IsEnabled() const
{
	return m_enabled;
}

void OvPhysics::Entities::PhysicalObject::UpdateBodyTransform()
{
	const OvMaths::FVector3& position = m_transform->GetWorldPosition();
	const OvMaths::FQuaternion& rotation = m_transform->GetWorldRotation();

	// The body is only moved when its transform was, which most static bodies never are
	if (!IsSamePose(position, rotation, m_bodyPosition, m_bodyRotation))
	{
		m_bodyPosition = position;
		m_bodyRotation = rotation;

		// Moved elsewhere, an interpolated body starts again from there rather than sliding to it
		ResetPhysicsPose(position, rotation);

		// What rested on it where it was, and what it now meets where it is, wake up, and so does the body itself
		WakeNeighbours();

		m_bodyInterface->SetPositionAndRotation(
			m_body->GetID(),
			Conversion::ToJoltVector3(position),
			Conversion::ToJoltQuaternion(rotation),
			JPH::EActivation::DontActivate
		);

		WakeNeighbours();
	}

	if (OvMaths::FVector3::Distance(m_transform->GetWorldScale(), m_previousScale) >= 0.01f)
	{
		RecreateBody();
	}
}

void OvPhysics::Entities::PhysicalObject::UpdateFTransform()
{
	if (!m_body->IsDynamic())
	{
		return;
	}

	const OvMaths::FVector3 position = Conversion::ToOvVector3(m_body->GetPosition());
	const OvMaths::FQuaternion rotation = Conversion::ToOvQuaternion(m_body->GetRotation());

	// World setters recompute the local transform (and its scale) from the matrices, so they are only used when required
	if (m_transform->HasParent())
	{
		m_transform->SetWorldPosition(position);
		m_transform->SetWorldRotation(rotation);
	}
	else
	{
		m_transform->SetLocalPosition(position);
		m_transform->SetLocalRotation(rotation);
	}

	m_bodyPosition = m_transform->GetWorldPosition();
	m_bodyRotation = m_transform->GetWorldRotation();

	if (m_interpolated)
	{
		RecordPhysicsPose(position, rotation);
	}
}

void OvPhysics::Entities::PhysicalObject::ApplyInterpolation(float p_alpha)
{
	if (!m_interpolated || !m_hasPhysicsPose || !m_enabled || !m_body->IsDynamic())
	{
		return;
	}

	// A script moved the transform since the physics did: it is teleported there at the next step, not interpolated
	if (!IsSamePose(m_transform->GetWorldPosition(), m_transform->GetWorldRotation(), m_bodyPosition, m_bodyRotation))
	{
		return;
	}

	const OvMaths::FVector3 position = OvMaths::FVector3::Lerp(m_previousPhysicsPosition, m_physicsPosition, p_alpha);
	const OvMaths::FQuaternion rotation = OvMaths::FQuaternion::Normalize(OvMaths::FQuaternion::Slerp(m_previousPhysicsRotation, m_physicsRotation, p_alpha));

	if (m_transform->HasParent())
	{
		m_transform->SetWorldPosition(position);
		m_transform->SetWorldRotation(rotation);
	}
	else
	{
		m_transform->SetLocalPosition(position);
		m_transform->SetLocalRotation(rotation);
	}

	m_bodyPosition = m_transform->GetWorldPosition();
	m_bodyRotation = m_transform->GetWorldRotation();
}

void OvPhysics::Entities::PhysicalObject::RecreateBody()
{
	// Drawn between its last two steps, an interpolated body is made again where the physics has it, not where it is
	// drawn: it goes on from there, rather than back by a share of a step
	const bool drawnInterpolated = m_interpolated && m_hasPhysicsPose && m_body->IsDynamic() &&
		IsSamePose(m_transform->GetWorldPosition(), m_transform->GetWorldRotation(), m_bodyPosition, m_bodyRotation);

	CreateBody(DestroyBody());

	if (drawnInterpolated && m_body->IsDynamic())
	{
		m_bodyInterface->SetPositionAndRotation(
			m_body->GetID(),
			Conversion::ToJoltVector3(m_physicsPosition),
			Conversion::ToJoltQuaternion(m_physicsRotation),
			JPH::EActivation::DontActivate
		);
	}
	else if (m_hasPhysicsPose)
	{
		// A script moved it since the last step: that step is not where the physics has it anymore, and the body made again
		// after this one is not to go back there
		ResetPhysicsPose(m_bodyPosition, m_bodyRotation);
	}
}

void OvPhysics::Entities::PhysicalObject::Consider()
{
	if (!m_considered)
	{
		m_considered = true;
		m_bodyInterface->AddBody(m_body->GetID(), m_body->IsStatic() ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);

		// A sleeping body would not see a body appear where it rests, a static one above all
		WakeNeighbours();
	}
}

void OvPhysics::Entities::PhysicalObject::Unconsider()
{
	if (m_considered)
	{
		// What rests on it would stay up, asleep, once it is gone
		WakeNeighbours();

		m_considered = false;
		m_bodyInterface->RemoveBody(m_body->GetID());
	}
}

void OvPhysics::Entities::PhysicalObject::CreateBody(const Settings::BodySettings & p_bodySettings)
{
	OVASSERT(m_bodyInterface != nullptr, "A PhysicsEngine must exist before creating a PhysicalObject");

	m_previousScale = m_transform->GetWorldScale();
	m_bodyPosition = m_transform->GetWorldPosition();

	// A character's capsule stays upright, whatever way its actor faces
	m_bodyRotation = IsCharacter() ? OvMaths::FQuaternion::Identity : m_transform->GetWorldRotation();
	m_linearFactor = p_bodySettings.linearFactor;
	m_angularFactor = p_bodySettings.angularFactor;

	// Jolt cannot simulate a dynamic body without any degree of freedom, such a body is simulated as kinematic
	const JPH::EAllowedDOFs allowedDOFs = ToAllowedDOFs(m_linearFactor, m_angularFactor);
	const bool isStatic = IsStatic();
	const bool isDynamic = !isStatic && !IsKinematic() && allowedDOFs != JPH::EAllowedDOFs::None;

	JPH::BodyCreationSettings bodyCreationSettings(
		CreateShape({ std::abs(m_previousScale.x), std::abs(m_previousScale.y), std::abs(m_previousScale.z) }),
		Conversion::ToJoltVector3(m_bodyPosition),
		Conversion::ToJoltQuaternion(m_bodyRotation),
		isStatic ? JPH::EMotionType::Static : isDynamic ? JPH::EMotionType::Dynamic : JPH::EMotionType::Kinematic,
		m_layer
	);

	bodyCreationSettings.mAllowedDOFs = isDynamic ? allowedDOFs : JPH::EAllowedDOFs::All;

	// A static body has no mass
	if (!isStatic && m_massParts.empty())
	{
		bodyCreationSettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
		bodyCreationSettings.mMassPropertiesOverride.mMass = std::max(kMinimumMass, m_mass);
	}
	else if (!isStatic)
	{
		const JPH::RefConst<JPH::Shape> bare = bodyCreationSettings.GetShape();
		const JPH::Vec3 center = FindCenter(m_massParts, m_previousScale);

		bodyCreationSettings.SetShape(new JPH::OffsetCenterOfMassShape(bare, center - bare->GetCenterOfMass()));
		bodyCreationSettings.mOverrideMassProperties = JPH::EOverrideMassProperties::MassAndInertiaProvided;
		bodyCreationSettings.mMassPropertiesOverride = AddParts(m_massParts, *bare, m_previousScale);
	}

	bodyCreationSettings.mIsSensor = p_bodySettings.isTrigger && !IsCharacter();
	bodyCreationSettings.mMotionQuality = ToMotionQuality(m_collisionMode);
	// A body at rest sleeps until something wakes it (see IsSleeping); a character's body follows its controller
	bodyCreationSettings.mAllowSleeping = !IsCharacter();
	bodyCreationSettings.mFriction = p_bodySettings.friction;
	bodyCreationSettings.mRestitution = p_bodySettings.restitution;
	bodyCreationSettings.mLinearDamping = 0.0f;
	bodyCreationSettings.mAngularDamping = 0.0f;
	bodyCreationSettings.mUserData = reinterpret_cast<JPH::uint64>(this);

	if (isDynamic)
	{
		bodyCreationSettings.mLinearVelocity = Conversion::ToJoltVector3(p_bodySettings.linearVelocity);
		bodyCreationSettings.mAngularVelocity = Conversion::ToJoltVector3(p_bodySettings.angularVelocity);
	}

	m_body = m_bodyInterface->CreateBody(bodyCreationSettings);

	OVASSERT(m_body != nullptr, "Unable to create a physical body, the maximum number of bodies has been reached");

	if (m_enabled)
		Consider();
}

OvPhysics::Settings::BodySettings OvPhysics::Entities::PhysicalObject::DestroyBody()
{
	BodySettings result
	{
		Conversion::ToOvVector3(m_body->GetLinearVelocity()),
		Conversion::ToOvVector3(m_body->GetAngularVelocity()),
		m_linearFactor,
		m_angularFactor,
		GetBounciness(),
		GetFriction(),
		IsTrigger(),
		IsKinematic()
	};

	Unconsider();

	m_bodyInterface->DestroyBody(m_body->GetID());
	m_body = nullptr;

	return result;
}
