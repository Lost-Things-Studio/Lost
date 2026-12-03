/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>

#include <OvAudio/Settings/AudioEffectSettings.h>

namespace
{
	float Bound(float p_value, float p_min, float p_max, float p_default)
	{
		return std::isfinite(p_value) ? std::clamp(p_value, p_min, p_max) : p_default;
	}
}

OvAudio::Settings::AudioEffectSettings OvAudio::Settings::AudioEffectSettings::For(EAudioEffect p_type)
{
	AudioEffectSettings settings;
	settings.type = p_type;
	settings.wet = p_type == EAudioEffect::REVERB ? 0.3f : 1.0f;
	return settings;
}

OvAudio::Settings::AudioEffectSettings OvAudio::Settings::AudioEffectSettings::Sanitized() const
{
	const AudioEffectSettings defaults = For(type);
	AudioEffectSettings result = *this;

	result.wet = Bound(wet, 0.0f, 1.0f, defaults.wet);
	result.frequency = Bound(frequency, 10.0f, 20000.0f, defaults.frequency);
	result.resonance = Bound(resonance, 0.1f, 20.0f, defaults.resonance);
	result.delay = Bound(delay, 0.01f, 2.0f, defaults.delay);
	result.decay = Bound(decay, 0.0f, 0.95f, defaults.decay);
	result.damping = Bound(damping, 0.0f, type == EAudioEffect::ECHO ? 0.95f : 1.0f, defaults.damping);
	result.roomSize = Bound(roomSize, 0.0f, 1.0f, defaults.roomSize);
	result.width = Bound(width, 0.0f, 1.0f, defaults.width);

	return result;
}
