/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <OvMaths/FVector3.h>

namespace OvPhysics::Settings
{
	/**
	* A mass a part of a ragdoll carries, fixed to it at a point: a piece of armour, a pack, a tool on a belt
	*/
	struct RagdollLoad
	{
		float mass = 0.0f;

		/* Where it is, in the body's own space */
		OvMaths::FVector3 position = OvMaths::FVector3::Zero;
	};
}
