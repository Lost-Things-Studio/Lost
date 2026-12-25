#pragma once

#include <optional>

#include <OvMaths/FVector3.h>

namespace OvPhysics::Settings
{
	/**
	* A part of what a physical object weighs: the head of a hammer, the engine of a car
	*/
	struct MassPart
	{
		/* In kilograms, above 0 */
		float mass = 0.0f;

		/* Where its middle is, in the object's own space */
		OvMaths::FVector3 position = OvMaths::FVector3::Zero;

		/* Half of the box its mass fills, along the object's own axes. Without it, it is as spread as over the object's shape */
		std::optional<OvMaths::FVector3> halfExtents;
	};
}
