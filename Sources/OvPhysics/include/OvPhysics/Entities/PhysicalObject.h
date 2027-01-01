/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <any>
#include <cstdint>
#include <memory>
#include <vector>

#include <OvMaths/FTransform.h>
#include <OvTools/Eventing/Event.h>
#include <OvPhysics/Settings/BodySettings.h>
#include <OvPhysics/Settings/MassPart.h>

namespace OvPhysics::Core { class PhysicsEngine; }

namespace JPH
{
	class Body;
	class BodyInterface;
	class Shape;
}

namespace OvPhysics::Entities
{
	/**
	* Base class for any entity that is physical
	*/
	class PhysicalObject
	{
	public:
		friend class OvPhysics::Core::PhysicsEngine;

		/**
		* Defines some collision detection modes that a physical object can have
		*/
		enum class ECollisionDetectionMode
		{
			DISCRETE,
			CONTINUOUS
		};

		/**
		* PhysicalObject constructor (Internal transform management)
		*/
		PhysicalObject();

		/**
		* PhysicalObject constructor (External transform management)
		* @param p_shapeType
		* @param p_transform
		*/
		PhysicalObject(OvMaths::FTransform& p_transform);

		/**
		* PhysicalObject destructor (Free memory if the transform is internally managed)
		*/
		virtual ~PhysicalObject();

		/**
		* Add a force to the physical object
		* @param p_force
		*/
		virtual void AddForce(const OvMaths::FVector3& p_force);

		/**
		* Add an impulse to the physical object
		* @param p_impulse
		*/
		virtual void AddImpulse(const OvMaths::FVector3& p_impulse);

		/**
		* Adds a force at a point, applied over the next physics step: out of line with the center of mass, it turns the
		* physical object as well
		* @param p_force
		* @param p_point (in world space)
		*/
		virtual void AddForceAtPoint(const OvMaths::FVector3& p_force, const OvMaths::FVector3& p_point);

		/**
		* Adds an impulse at a point: out of line with the center of mass, it turns the physical object as well
		* @param p_impulse
		* @param p_point (in world space)
		*/
		virtual void AddImpulseAtPoint(const OvMaths::FVector3& p_impulse, const OvMaths::FVector3& p_point);

		/**
		* Adds a torque, applied over the next physics step. It does nothing to a character controller
		* @param p_torque (in world space, along the axis it turns about)
		*/
		void AddTorque(const OvMaths::FVector3& p_torque);

		/**
		* Adds an angular impulse: the angular velocity changes at once. It does nothing to a character controller
		* @param p_impulse (in world space, along the axis it turns about)
		*/
		void AddAngularImpulse(const OvMaths::FVector3& p_impulse);

		/**
		* Returns the torque that gives the physical object an angular acceleration, as its mass is spread and it is turned
		* now. The axes its angular factor locks take none, and neither does what the physics does not turn: a static or
		* kinematic object, a character controller
		* @param p_angularAcceleration (in world space, in radians a second squared)
		*/
		OvMaths::FVector3 GetTorqueFor(const OvMaths::FVector3& p_angularAcceleration) const;

		/**
		* Clear forces
		*/
		virtual void ClearForces();

		/**
		* Returns the mass of the physical object
		*/
		float GetMass() const;

		/**
		* Returns the center of mass of the physical object, in world space: the middle of its shape, or where its parts
		* have it (see SetMassParts)
		*/
		OvMaths::FVector3 GetCenterOfMass() const;

		/**
		* Returns the collision detection mode of the physical object
		*/
		const ECollisionDetectionMode& GetCollisionDetectionMode() const;

		/**
		* Returns the bounciness of the physical object
		*/
		float GetBounciness() const;

		/**
		* Returns the friction of the physical object
		*/
		float GetFriction()	const;

		/**
		* Returns the linear velocity of the physical object
		*/
		virtual OvMaths::FVector3 GetLinearVelocity() const;

		/**
		* Returns the angular of the physical object
		*/
		OvMaths::FVector3 GetAngularVelocity() const;

		/**
		* Returns the linear factor of the physical object
		*/
		OvMaths::FVector3 GetLinearFactor()	const;

		/**
		* Returns the angular factor of the physical object
		*/
		OvMaths::FVector3 GetAngularFactor() const;

		/**
		* Returns true if the physical object is a trigger
		*/
		bool IsTrigger() const;

		/**
		* Returns true if the physical object is kinematic
		*/
		bool IsKinematic() const;

		/**
		* Returns true if the physical object is static: it never moves by itself, never sleeps nor wakes up, and its
		* body is only moved when its transform changes
		*/
		bool IsStatic() const;

		/**
		* Returns true if the physical object is a character controller: its body is kinematic, never static nor a
		* trigger, and the controller moves it
		*/
		virtual bool IsCharacter() const;

		/**
		* Returns true if the physical object is debris: it rests on the world but goes through the dynamic bodies, the
		* characters, the ragdolls and other debris, raises no collision nor trigger event, and no query ever meets it.
		* Its collision layer still applies to what it rests on
		*/
		bool IsDebris() const;

		/**
		* Defines if the transform of the physical object is interpolated between its last two physics steps, so that
		* it moves smoothly at any frame rate. Only a body the physics moves (a dynamic body, a character controller)
		* is interpolated
		* @param p_interpolated
		*/
		void SetInterpolated(bool p_interpolated);

		/**
		* Returns true if the transform of the physical object is interpolated between its last two physics steps
		*/
		bool IsInterpolated() const;

		/**
		* Returns a reference to the transform of the physical object
		*/
		OvMaths::FTransform& GetTransform();

		/**
		* Defines a new mass for the physical object, spread evenly over its shape
		* @param p_mass
		*/
		void SetMass(float p_mass);

		/**
		* Spreads the mass of the physical object over parts, in place of over its shape: it weighs what they weigh
		* together, its center of mass is theirs, and it is as hard to turn as they are far from it. What collides stays its
		* shape. The parts follow the scale of its transform, as the shape does. Its forces, its contacts and the motion of
		* its points go on. Without any part, the mass it has by then is spread evenly over its shape again, as by SetMass.
		* It does nothing to a character controller, and a static physical object has them once it moves
		* @param p_parts (a mass above 0 each)
		*/
		void SetMassParts(const std::vector<Settings::MassPart>& p_parts);

		/**
		* Defines a new collision detection mode for the physical object
		* @param p_mode
		*/
		void SetCollisionDetectionMode(ECollisionDetectionMode p_mode);

		/**
		* Defines a new bounciness for the physical object
		* @param p_bounciness
		*/
		void SetBounciness(float p_bounciness);

		/**
		* Defines a new friction for the physical object
		* @param p_mass
		*/
		void SetFriction(float p_friction);

		/**
		* Defines a new linear velocity for the physical object
		* @param p_linearVelocity
		*/
		virtual void SetLinearVelocity(const OvMaths::FVector3& p_linearVelocity);

		/**
		* Defines a new angular velocity for the physical object
		* @param p_angularVelocity
		*/
		void SetAngularVelocity(const OvMaths::FVector3& p_angularVelocity);

		/**
		* Defines a new linear factor for the physical object
		* @param p_linearFactor
		*/
		void SetLinearFactor(const OvMaths::FVector3& p_linearFactor);

		/**
		* Defines a new angular factor for the physical object
		* @param p_angularFactor
		*/
		void SetAngularFactor(const OvMaths::FVector3& p_angularFactor);

		/**
		* Defines if the physical object should be a trigger or not
		* @param p_trigger
		*/
		void SetTrigger(bool p_trigger);

		/**
		* Defines if the physical object should be kinematic or not
		* @param p_kinematic
		*/
		void SetKinematic(bool p_kinematic);

		/**
		* Defines if the physical object should be static or not (a static object ignores the kinematic setting)
		* @param p_static
		*/
		void SetStatic(bool p_static);

		/**
		* Defines if the physical object is debris (see IsDebris). Its body is created again: set it once. A character is
		* never debris
		* @param p_debris
		*/
		void SetDebris(bool p_debris);

		/**
		* Puts the physical object on a collision layer (0 to PhysicsSettings::kLayerCount - 1): which layers collide
		* is set by the physics engine's settings. Out of range, the layer is clamped
		* @param p_layer
		*/
		void SetLayer(uint16_t p_layer);

		/**
		* Returns the collision layer of the physical object
		*/
		uint16_t GetLayer() const;

		/**
		* Has the physical object and another go through each other, or collide again as their layers have them do, from the
		* next simulation step. The queries still meet both. It lasts as long as the two of them do, and is not serialized
		* @param p_other
		* @param p_ignored
		*/
		void SetIgnored(PhysicalObject& p_other, bool p_ignored);

		/**
		* Returns true if the physical object and the other were told to go through each other
		* @param p_other
		*/
		bool IsIgnoring(const PhysicalObject& p_other) const;

		/**
		* Wakes the body up if it sleeps, so that it sees a change of what it collides with
		*/
		void WakeUp();

		/**
		* Returns true if the body sleeps: a dynamic or kinematic body left at rest long enough stops being simulated
		* until something wakes it (a force, an impulse, a velocity, a move, a body moved, added or removed around it, a
		* change of layer or gravity). Never true for a static body, a character or a body not in the simulation
		*/
		bool IsSleeping() const;

		/**
		* Returns true if the body is in the simulation and not simulated: static, or sleeping. Two bodies at rest that
		* touch keep touching, though the simulation no longer reports their contact
		*/
		bool IsAtRest() const;

		/**
		* Defines if the physical object should be enabled or not
		* @param p_enabled
		*/
		void SetEnabled(bool p_enabled);

		/**
		* Returns true if the physical object is enabled
		*/
		bool IsEnabled() const;

		/**
		* Returns the user data associated to this physical object instance
		*/
		template <typename T> T		GetUserData() const		{ return std::any_cast<T>(m_userData); }

		/**
		* Defines the user data associated to this physical object instance
		* @param p_data
		*/
		template <typename T> void	SetUserData(T p_data)	{ m_userData = p_data; }

	protected:
		void Init();
		void RecreateBody();

		/**
		* Creates the collision shape of the physical object
		* @param p_scale
		* @return A new shape, owned by the body it is given to
		*/
		virtual JPH::Shape* CreateShape(const OvMaths::FVector3& p_scale) const = 0;

		/**
		* Returns true if the shape of the physical object can only be used by a static body
		*/
		virtual bool MustBeStatic() const;

		void Consider();
		void Unconsider();

		/**
		* Wakes the bodies that touch or nearly touch this one, and this one: what rests on it or under it sees its
		* change (a move, its removal, a layer or a trigger flag changed)
		*/
		void WakeNeighbours();

		/* Needed by the physics engine */
		virtual void UpdateBodyTransform();
		virtual void UpdateFTransform();

		/**
		* Moves the transform between the last two physics poses, when it is interpolated and nothing else moved it
		* since the physics did
		* @param p_alpha (0 at the previous pose, 1 at the last one)
		*/
		virtual void ApplyInterpolation(float p_alpha);

		/**
		* Keeps the pose the physics gave at the end of a step, and the one before
		* @param p_position
		* @param p_rotation
		*/
		void RecordPhysicsPose(const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation);

		/**
		* After an update of several steps, brings the previous pose kept to the step before the last, along the way the
		* update went: the interpolation then moves between the last two steps, as after an update of one
		* @param p_stepCount
		*/
		void KeepLastStepOf(int p_stepCount);

		/**
		* Forgets the poses kept: the object starts again from where it is, without moving between two poses
		* @param p_position
		* @param p_rotation
		*/
		void ResetPhysicsPose(const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation);

	private:
		/* Internal */
		void CreateBody(const Settings::BodySettings& p_bodySettings);
		Settings::BodySettings DestroyBody();

	public:
		OvTools::Eventing::Event<PhysicalObject&>			CollisionStartEvent;
		OvTools::Eventing::Event<PhysicalObject&>			CollisionStayEvent;
		OvTools::Eventing::Event<PhysicalObject&>			CollisionStopEvent;

		OvTools::Eventing::Event<PhysicalObject&>			TriggerStartEvent;
		OvTools::Eventing::Event<PhysicalObject&>			TriggerStayEvent;
		OvTools::Eventing::Event<PhysicalObject&>			TriggerStopEvent;

	protected:
		/* Transform stuff */
		OvMaths::FTransform* const		m_transform;
		const bool						m_internalTransform;

		/* Settings */
		float					m_mass = 1.f;
		std::vector<Settings::MassPart>	m_massParts;
		bool					m_kinematic = false;
		bool					m_static = false;
		bool					m_debris = false;
		uint16_t				m_layer = 0;
		std::vector<PhysicalObject*> m_ignored; // Those it goes through, each of which has it in its own
		bool					m_trigger = false;
		bool					m_enabled = true;
		bool					m_considered = false;
		bool					m_interpolated = false;
		ECollisionDetectionMode m_collisionMode = ECollisionDetectionMode::DISCRETE;
		OvMaths::FVector3		m_linearFactor = OvMaths::FVector3::One;
		OvMaths::FVector3		m_angularFactor = OvMaths::FVector3::One;

		/* Other */
		std::any m_userData;
		OvMaths::FVector3 m_previousScale = { 0.0f, 0.0f, 0.0f };
		OvMaths::FVector3 m_bodyPosition;
		OvMaths::FQuaternion m_bodyRotation;

		/* The last two poses the physics gave, for interpolation */
		bool m_hasPhysicsPose = false;
		OvMaths::FVector3 m_previousPhysicsPosition;
		OvMaths::FVector3 m_physicsPosition;
		OvMaths::FQuaternion m_previousPhysicsRotation;
		OvMaths::FQuaternion m_physicsRotation;
		static OvTools::Eventing::Event<PhysicalObject&>	CreatedEvent;
		static OvTools::Eventing::Event<PhysicalObject&>	DestroyedEvent;

		/* Jolt relatives */
		JPH::BodyInterface*		m_bodyInterface = nullptr;
		JPH::Body*				m_body = nullptr;

	protected:
		static constexpr float kMinimumShapeRadius = 0.001f;
	};
}