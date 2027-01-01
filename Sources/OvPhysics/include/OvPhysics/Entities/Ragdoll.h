/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <OvMaths/FQuaternion.h>
#include <OvMaths/FVector3.h>
#include <OvPhysics/Settings/RagdollLoad.h>
#include <OvPhysics/Settings/RagdollPartSettings.h>

namespace JPH { class PhysicsSystem; }

namespace OvPhysics::Entities
{
	/**
	* A body made of capsules joined by swing-twist constraints, simulated from its creation to its destruction.
	* Its bodies carry no PhysicalObject: raycasts never see them and they raise no collision event
	*/
	class Ragdoll
	{
	public:
		/**
		* Creates the ragdoll and adds it to the simulation, every part moving at the given velocity
		* @param p_system
		* @param p_parts (a parent always comes before its children)
		* @param p_linearVelocity
		* @param p_objectLayer
		* @param p_groupID (unique to this ragdoll, its parts colliding with each other's through it)
		* @param p_keepMasses (false to even the masses out along the limbs, which is steadier: no part then weighs less
		* than four fifths of the one it hangs from)
		*/
		Ragdoll(
			JPH::PhysicsSystem& p_system,
			const std::vector<Settings::RagdollPartSettings>& p_parts,
			const OvMaths::FVector3& p_linearVelocity,
			uint16_t p_objectLayer,
			uint32_t p_groupID,
			bool p_keepMasses = false
		);

		/**
		* Removes the ragdoll from the simulation
		*/
		~Ragdoll();

		Ragdoll(const Ragdoll&) = delete;
		Ragdoll& operator=(const Ragdoll&) = delete;

		/**
		* Returns false when the parts could not be made into a ragdoll (none, a parent after its child, no body left)
		*/
		bool IsValid() const;

		/**
		* Returns the number of parts
		*/
		size_t GetPartCount() const;

		/**
		* Returns the time a driven ragdoll is drawn at in a frame that is ahead of the last step, from that step: the
		* frame's own, for it to stand with the pose its root is pulled to. Once its root is let go, there is none to stand
		* with: it is drawn a step later, between the last two steps, below zero, where what stops it has stopped it. It
		* goes from one to the other within a fraction of a second
		* @param p_ahead (seconds past the last step)
		*/
		float GetDrawnTime(float p_ahead) const;

		/**
		* Returns where a part's body stands (world space), or where it will stand a while past the last step, moving
		* on as it moves: a frame drawn between two steps shows the body where it is at the frame's time. Below zero, it is
		* where a driven ragdoll's stood between the last two steps
		* @param p_part
		* @param p_time (seconds from the last step)
		*/
		OvMaths::FVector3 GetPartPosition(size_t p_part, float p_time = 0.0f) const;

		/**
		* Returns how a part's body is turned (world space), or how it will be a while past the last step, turning on
		* as it turns, up to the end of its joint's range. Below zero, it is how a driven ragdoll's was between the last two
		* steps
		* @param p_part
		* @param p_time (seconds from the last step)
		*/
		OvMaths::FQuaternion GetPartRotation(size_t p_part, float p_time = 0.0f) const;

		/**
		* Pushes a part, waking the ragdoll up
		* @param p_part
		* @param p_impulse
		*/
		void AddImpulse(size_t p_part, const OvMaths::FVector3& p_impulse);

		/**
		* Returns how fast a part's body moves (world space)
		* @param p_part
		*/
		OvMaths::FVector3 GetPartLinearVelocity(size_t p_part) const;

		/**
		* Returns how fast a part's body turns, in radians per second about each axis (world space)
		* @param p_part
		*/
		OvMaths::FVector3 GetPartAngularVelocity(size_t p_part) const;

		/**
		* Returns the centre of mass of every part together (world space)
		*/
		OvMaths::FVector3 GetCenterOfMass() const;

		/**
		* Returns the mass of every part together, in kilograms
		*/
		float GetMass() const;

		/**
		* Has a part carry masses fixed to it, in place of those it carried, waking the ragdoll up: it weighs them too, its
		* centre of mass goes towards them, and it is as much harder to turn as they are far from it. None takes them all
		* away. A load whose mass is not above zero, or whose place is not a number, is left out
		* @param p_part
		* @param p_loads
		*/
		void SetPartLoads(size_t p_part, const std::vector<Settings::RagdollLoad>& p_loads);

		/**
		* Puts a part on a collision layer, from the next step on, waking the ragdoll up. Its layer is the one the ragdoll
		* is made on until then. Two parts that touch as the ragdoll is made still go through each other, on any layer
		* @param p_part
		* @param p_layer (0 to 15, clamped)
		*/
		void SetPartLayer(size_t p_part, uint16_t p_layer);

		/**
		* Returns the collision layer of a part
		* @param p_part
		*/
		uint16_t GetPartLayer(size_t p_part) const;

		/**
		* Leaves a part's joint a share of its range, around the same middle, from the next step on, waking the ragdoll up.
		* The whole of it until then. A part that stands past the end of what is left comes back within a few steps
		* @param p_part
		* @param p_share (0 to 1, clamped)
		*/
		void SetPartRange(size_t p_part, float p_share);

		/**
		* Returns the share of its range a part's joint has
		* @param p_part
		*/
		float GetPartRange(size_t p_part) const;

		/**
		* Sets how many times the solver goes over the ragdoll's joints at each step: over the velocities, then to bring the
		* joints back together and within their ranges. More of them give less under a heavy blow, and cost more. A step takes
		* the most asked of what touches one another, the world's included
		* @param p_velocity (up to 255, 0 for the default: 30 when driven, else the world's)
		* @param p_position (up to 255, 0 for the default: 8 when driven, else the world's)
		*/
		void SetIterations(uint32_t p_velocity, uint32_t p_position);

		/**
		* Starts or stops driving the ragdoll towards the targets: each joint's motors turn its part towards its target
		* rotation over its parent part, and the root is pulled towards its target in the world. A driven ragdoll never
		* sleeps; one that is not driven hangs loose, its motors off
		* @param p_driven
		* @param p_linearVelocity how fast the root's first target goes: no velocity can be told from a single target, and one
		* taken to hold still would brake a ragdoll that starts on the move
		*/
		void SetDriven(bool p_driven, const OvMaths::FVector3& p_linearVelocity = OvMaths::FVector3::Zero);

		/**
		* Returns true while the ragdoll is driven
		*/
		bool IsDriven() const;

		/**
		* Sets how hard a part's motors turn it towards its target, from 0 (limp) to 1 (stiff), clamped. The root has no
		* joint: its pull is set by SetRootStrength
		* @param p_part
		* @param p_strength
		*/
		void SetPartStrength(size_t p_part, float p_strength);

		/**
		* Returns how hard a part's motors turn it towards its target
		* @param p_part
		*/
		float GetPartStrength(size_t p_part) const;

		/**
		* Sets how hard the root is pulled towards its target, from 0 (free, the ragdoll falls) to 1 (held there),
		* clamped
		* @param p_strength
		*/
		void SetRootStrength(float p_strength);

		/**
		* Returns how hard the root is pulled towards its target
		*/
		float GetRootStrength() const;

		/**
		* Sets how much more than its own part a joint's springs are made for: the inertia of the part and of every part
		* below it, up to this many times the part's own. At 1, the default, a joint gives way to what it carries as much
		* as that is heavier than its part; higher, a short part holds a heavy one above it. Never under 1
		* @param p_load
		*/
		void SetJointLoad(float p_load);

		/**
		* Returns how many times its own part's inertia a joint's springs are made for, at most
		*/
		float GetJointLoad() const;

		/**
		* Sets the rotation a part is turned towards, over its parent part's body. Ignored for the root. The target is
		* taken to turn on as it turned since the previous one, as the root's
		* @param p_part
		* @param p_rotation
		* @param p_ahead (seconds past the last step: the time of a pose taken between two steps)
		*/
		void SetPartTarget(size_t p_part, const OvMaths::FQuaternion& p_rotation, float p_ahead = 0.0f);

		/**
		* Sets where the root is pulled towards (world space). The target is taken to move on as it moved since the
		* previous one, over the simulation time between them, so that a root following a moving target does not trail
		* behind it. A target that jumps further than a body could move is taken as still
		* @param p_position
		* @param p_rotation
		* @param p_ahead (seconds past the last step: the time of a pose taken between two steps)
		*/
		void SetRootTarget(const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation, float p_ahead = 0.0f);

		/**
		* Returns how far the root stands from its target, and in which direction (world space), or zero without one
		*/
		OvMaths::FVector3 GetRootOffset() const;

	private:
		struct Implementation;
		std::unique_ptr<Implementation> m_implementation;
	};
}
