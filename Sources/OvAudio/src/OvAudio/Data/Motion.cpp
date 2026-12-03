/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <cmath>

#include <OvAudio/Data/Motion.h>

const OvMaths::FVector3& OvAudio::Data::Motion::Track(const OvMaths::FVector3& p_position, float p_deltaTime)
{
	const bool moved = m_position.has_value() && std::isfinite(p_deltaTime) && p_deltaTime > 0.0f;
	const OvMaths::FVector3 previous = m_position.value_or(p_position);
	m_position = p_position;

	if (!moved)
	{
		return m_velocity;
	}

	const OvMaths::FVector3 measured = (p_position - previous) / p_deltaTime;
	const float speed = OvMaths::FVector3::Length(measured);

	// Faster than sound, or no number: a jump, heard as nothing moving rather than as a sudden whine
	if (!std::isfinite(speed) || speed > kSpeedOfSound)
	{
		m_velocity = OvMaths::FVector3::Zero;
		return m_velocity;
	}

	const float share = 1.0f - std::exp(-p_deltaTime / kSmoothing);
	m_velocity += (measured - m_velocity) * share;
	return m_velocity;
}

void OvAudio::Data::Motion::Reset()
{
	m_position.reset();
	m_velocity = OvMaths::FVector3::Zero;
}

const OvMaths::FVector3& OvAudio::Data::Motion::GetVelocity() const
{
	return m_velocity;
}
