/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <optional>

#include <OvMaths/FVector3.h>

namespace OvAudio::Data
{
	/**
	* Follows the movement of a source or a listener, frame after frame, to give the velocity the Doppler effect is
	* worked out from
	*/
	class Motion
	{
	public:
		/**
		* In metres a second. A step faster than sound is taken for a jump (a teleport, a respawn): it moves nothing
		*/
		static constexpr float kSpeedOfSound = 343.0f;

		/**
		* In seconds: a change of speed is heard over about this long, so that a movement that comes by jolts (a body
		* moved at the physics' steps rather than the frames') is not heard as a warble
		*/
		static constexpr float kSmoothing = 0.1f;

		/**
		* Follows the position reached after a step, and returns the velocity. The first position, and one reached in a
		* step of 0 (a pause, a frame no time went by), move nothing: the velocity stays as it was
		* @param p_position
		* @param p_deltaTime (in seconds)
		*/
		const OvMaths::FVector3& Track(const OvMaths::FVector3& p_position, float p_deltaTime);

		/**
		* Forgets the movement: still, until a position is followed twice
		*/
		void Reset();

		/**
		* Returns the velocity, in metres a second
		*/
		const OvMaths::FVector3& GetVelocity() const;

	private:
		std::optional<OvMaths::FVector3> m_position;
		OvMaths::FVector3 m_velocity = OvMaths::FVector3::Zero;
	};
}
