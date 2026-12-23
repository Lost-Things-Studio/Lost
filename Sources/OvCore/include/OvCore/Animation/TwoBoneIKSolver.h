/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <optional>

#include <OvMaths/FQuaternion.h>
#include <OvMaths/FVector3.h>

namespace OvCore::Animation
{
	/**
	* How a two-bone chain ended its solve
	*/
	enum class ETwoBoneIKState
	{
		IDLE,			// Not solved: no target, or no weight
		REACHED,		// The tip is on its goal
		OUT_OF_REACH,	// The goal is further than the chain reaches (or than its softness lets it): the tip stops short
		DEGENERATE		// A bone of no length, a goal on the root, or a number that is not finite: the pose is left alone
	};

	/**
	* How hard a two-bone chain follows its target, each from 0 (the animation) to 1
	*/
	struct TwoBoneIKSettings
	{
		float weight = 1.0f;			// The whole solve over the animation
		float positionWeight = 1.0f;	// How far the goal is from the animated tip towards the target
		float rotationWeight = 1.0f;	// How far the tip turns from its animated rotation to the target's
		float hintWeight = 1.0f;		// How far the chain turns about the root-goal line to bend towards the hint
		float softness = 0.0f;			// The share of the chain's length over which it slows down before it is straight (0 to 0.5)
	};

	/**
	* A chain of three joints (root, mid, tip: a shoulder, an elbow, a wrist) in the model's space: their positions and
	* global rotations as the pose has them, the goal, the hint the mid bends towards, and the axis it bends about
	*/
	struct TwoBoneIKInput
	{
		OvMaths::FVector3 rootPosition;
		OvMaths::FVector3 midPosition;
		OvMaths::FVector3 tipPosition;
		OvMaths::FQuaternion rootRotation;
		OvMaths::FQuaternion midRotation;
		OvMaths::FQuaternion tipRotation;
		OvMaths::FVector3 targetPosition;
		std::optional<OvMaths::FQuaternion> targetRotation;
		std::optional<OvMaths::FVector3> hintPosition;
		std::optional<OvMaths::FVector3> fallbackAxis;	// The bend axis when the chain is straight and has no hint (the last frame's)
		std::optional<OvMaths::FVector3> hingeAxis;		// The axis the mid turns about, in its own axes: a positive turn bends the chain
		std::optional<OvMaths::FQuaternion> hingeRest;	// The mid's rotation in the root's axes from which it turns about its hinge
	};

	/**
	* The chain's new global rotations, where its joints end up, and how far the tip stays from its goal
	*/
	struct TwoBoneIKResult
	{
		OvMaths::FQuaternion rootRotation;
		OvMaths::FQuaternion midRotation;
		OvMaths::FQuaternion tipRotation;
		OvMaths::FVector3 midPosition;
		OvMaths::FVector3 tipPosition;
		OvMaths::FVector3 bendAxis;		// The axis the mid bent about, for the next frame's fallback
		float reachError = 0.0f;		// From the solved tip to the goal (the target, moved back by the position weight)
		ETwoBoneIKState state = ETwoBoneIKState::IDLE;
	};

	/**
	* An analytic two-bone solver: the law of cosines bends the mid so that the root-tip distance is the root-goal
	* distance, the root turns the tip onto the goal, then turns about the root-goal line to bring the mid towards the
	* hint. The chain bends in the plane the animation gives it; a straight chain bends towards its hint, else about its
	* fallback axis, else about an axis square to it. With a hinge axis, a knee's or an elbow's, the mid turns about that
	* one alone and one way, whatever the pose, and it is the hinge that the hint turns: a chain that is nearly straight
	* does not twist. With the hinge's rest as well, the mid turns from there, and what else the pose had it do, a lean or a
	* twist no hinge has, goes. Bone lengths never change: a goal out of reach leaves the chain straight towards it, and the
	* softness makes it slow down before it gets there rather than snap straight.
	*/
	class TwoBoneIKSolver
	{
	public:
		/**
		* Solves a chain
		* @param p_input
		* @param p_settings
		*/
		static TwoBoneIKResult Solve(const TwoBoneIKInput& p_input, const TwoBoneIKSettings& p_settings);

		/**
		* Returns how far the tip reaches for a goal p_distance away from the root, on a chain p_length long, softened
		* over the last p_softness of its length: the distance itself up to the softened part, then a curve that comes
		* ever closer to the full length without reaching it
		* @param p_distance
		* @param p_length
		* @param p_softness (a share of the length, 0 for none)
		*/
		static float SoftDistance(float p_distance, float p_length, float p_softness);

		/**
		* Returns the shortest rotation that turns one direction onto another (any of them for opposite directions)
		* @param p_from
		* @param p_to
		*/
		static OvMaths::FQuaternion FromToRotation(const OvMaths::FVector3& p_from, const OvMaths::FVector3& p_to);

		/**
		* Returns a rotation by an angle about an axis
		* @param p_axis (of unit length)
		* @param p_angle (radians)
		*/
		static OvMaths::FQuaternion AngleAxis(const OvMaths::FVector3& p_axis, float p_angle);
	};
}
