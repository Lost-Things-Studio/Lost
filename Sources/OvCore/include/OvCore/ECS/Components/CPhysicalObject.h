/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <OvPhysics/Entities/PhysicalObject.h>

#include "OvCore/ECS/Components/AComponent.h"

namespace OvCore::ECS { class Actor; }

namespace OvCore::ECS::Components
{
	/**
	* Base class for any physical object
	*/
	class CPhysicalObject : public AComponent
	{
	public:
		/**
		* Constructor
		* @param p_owner
		*/
		CPhysicalObject(ECS::Actor& p_owner);

		/**
		* Add a force to the rigidbody
		* @param p_force
		*/
		void AddForce(const OvMaths::FVector3& p_force);

		/**
		* Add an impulse to the rigidbody
		* @param p_impulse
		*/
		void AddImpulse(const OvMaths::FVector3& p_impulse);

		/**
		* Adds a force at a point, applied over the next physics step (see OvPhysics::Entities::PhysicalObject)
		* @param p_force
		* @param p_point (in world space)
		*/
		void AddForceAtPoint(const OvMaths::FVector3& p_force, const OvMaths::FVector3& p_point);

		/**
		* Adds an impulse at a point (see OvPhysics::Entities::PhysicalObject)
		* @param p_impulse
		* @param p_point (in world space)
		*/
		void AddImpulseAtPoint(const OvMaths::FVector3& p_impulse, const OvMaths::FVector3& p_point);

		/**
		* Adds a torque, applied over the next physics step
		* @param p_torque (in world space)
		*/
		void AddTorque(const OvMaths::FVector3& p_torque);

		/**
		* Adds an angular impulse
		* @param p_impulse (in world space)
		*/
		void AddAngularImpulse(const OvMaths::FVector3& p_impulse);

		/**
		* Returns the torque that gives the body an angular acceleration, in radians a second squared
		* @param p_angularAcceleration (in world space)
		*/
		OvMaths::FVector3 GetTorqueFor(const OvMaths::FVector3& p_angularAcceleration) const;

		/**
		* Clear forces
		*/
		void ClearForces();

		/**
		* Returns the mass of the physical object
		*/
		float GetMass() const;

		/**
		* Returns the center of mass of the physical object, in world space
		*/
		OvMaths::FVector3 GetCenterOfMass() const;

		/**
		* Returns the collision detection mode of the physical object
		*/
		OvPhysics::Entities::PhysicalObject::ECollisionDetectionMode GetCollisionDetectionMode() const;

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
		OvMaths::FVector3 GetLinearVelocity() const;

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
		* Returns true if the physical object is static
		*/
		bool IsStatic() const;

		/**
		* Returns true if the physical object is debris: it rests on the world but goes through the living and other debris,
		* raises no event, and no query meets it
		*/
		bool IsDebris() const;

		/**
		* Returns true if the body sleeps: left at rest long enough, it is no longer simulated until something wakes it
		* (a force, an impulse, a velocity, a move, a body moved, added or removed around it, a change of layer or gravity)
		*/
		bool IsSleeping() const;

		/**
		* Wakes the body up if it sleeps
		*/
		void WakeUp();

		/**
		* Has the physical object and another go through each other, or collide again as their layers have them do, from the
		* next simulation step. It lasts as long as the two of them do, and is not serialized
		* @param p_other
		* @param p_ignored
		*/
		void SetIgnored(CPhysicalObject& p_other, bool p_ignored);

		/**
		* Returns true if the physical object and the other were told to go through each other
		* @param p_other
		*/
		bool IsIgnoring(const CPhysicalObject& p_other) const;

		/**
		* Returns the collision layer of the physical object (0 to OvPhysics::Settings::PhysicsSettings::kLayerCount - 1)
		*/
		uint16_t GetCollisionLayer() const;

		/**
		* Returns true if the actor's transform is interpolated between the last two physics steps
		*/
		bool IsInterpolated() const;

		/**
		* Defines a new mass for the physical object
		* @param p_mass
		*/
		void SetMass(float p_mass);

		/**
		* Spreads the mass of the physical object over parts, in place of over its shape, or over its shape again without any
		* @param p_parts (in the actor's space)
		*/
		void SetMassParts(const std::vector<OvPhysics::Settings::MassPart>& p_parts);

		/**
		* Defines a new collision detection mode for the physical object
		* @param p_mode
		*/
		void SetCollisionDetectionMode(OvPhysics::Entities::PhysicalObject::ECollisionDetectionMode p_mode);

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
		void SetLinearVelocity(const OvMaths::FVector3& p_linearVelocity);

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
		* Defines if the physical object is debris (see IsDebris). Its body is created again: set it once
		* @param p_debris
		*/
		void SetDebris(bool p_debris);

		/**
		* Puts the physical object on a collision layer: which layers collide is set by the project's physics settings.
		* Out of range, the layer is clamped
		* @param p_layer
		*/
		void SetCollisionLayer(uint16_t p_layer);

		/**
		* Defines if the actor's transform is interpolated between the last two physics steps, so that it moves
		* smoothly at any frame rate. Only a body the physics moves (a dynamic body, a character controller) is
		* interpolated; during OnFixedUpdate, the transform holds the pose of the physics
		* @param p_interpolated
		*/
		void SetInterpolated(bool p_interpolated);

		/**
		* Serialize the component
		* @param p_doc
		* @param p_node
		*/
		virtual void OnSerialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node) override;

		/**
		* Deserialize the component
		* @param p_doc
		* @param p_node
		*/
		virtual void OnDeserialize(tinyxml2::XMLDocument& p_doc, tinyxml2::XMLNode* p_node) override;

		/**
		* Defines how the component should be drawn in the inspector
		* @param p_root
		*/
		virtual void OnInspector(OvUI::Internal::WidgetContainer& p_root) override;

	protected:
		template <typename T> T& GetPhysicalObjectAs() const { return *static_cast<T*>(m_physicalObject.get()); }
		void Init();
		void BindListener();

		/**
		* Draws the list of collision layers in the inspector
		* @param p_root
		*/
		void DrawCollisionLayer(OvUI::Internal::WidgetContainer& p_root);

	private:
		virtual void OnEnable() override;
		virtual void OnDisable() override;

	public:
		OvTools::Eventing::Event<CPhysicalObject&> CollisionEnterEvent;
		OvTools::Eventing::Event<CPhysicalObject&> CollisionStayEvent;
		OvTools::Eventing::Event<CPhysicalObject&> CollisionExitEvent;

		OvTools::Eventing::Event<CPhysicalObject&> TriggerEnterEvent;
		OvTools::Eventing::Event<CPhysicalObject&> TriggerStayEvent;
		OvTools::Eventing::Event<CPhysicalObject&> TriggerExitEvent;

	protected:
		std::unique_ptr<OvPhysics::Entities::PhysicalObject> m_physicalObject;
	};

	template<>
	struct ComponentTraits<OvCore::ECS::Components::CPhysicalObject>
	{
		static constexpr std::string_view Name = "class OvCore::ECS::Components::CPhysicalObject";
	};
}