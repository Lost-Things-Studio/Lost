/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <OvAudio/Settings/EAudioEffect.h>

namespace OvAudio::Settings
{
	/**
	* An effect on a bus, or on the Master (see AudioEngine::SetEffect). Each type reads its own values and leaves the
	* others alone
	*/
	struct AudioEffectSettings
	{
		EAudioEffect type = EAudioEffect::REVERB;

		/**
		* How much of what is heard goes through the effect, from 0 (none of it) to 1. The filters replace the sound
		* with what they keep, the echo adds its repeats to it, the reverb mixes its reflections with the sound
		*/
		float wet = 1.0f;

		/**
		* LOW_PASS and HIGH_PASS: the tone, in hertz, where the filter cuts (10 to 20000)
		*/
		float frequency = 1000.0f;

		/**
		* LOW_PASS and HIGH_PASS: how much the tones about the frequency stand out (0.1 to 20). 0.707 for none
		*/
		float resonance = 0.707f;

		/**
		* ECHO: the time between the sound and its first repeat, and between two repeats, in seconds (0.01 to 2)
		*/
		float delay = 0.3f;

		/**
		* ECHO: how loud each repeat is, a share of the one before (0 to 0.95)
		*/
		float decay = 0.5f;

		/**
		* ECHO and REVERB: how fast the high tones die out, from 0 (not faster than the others) to 1 (0.95 for an echo)
		*/
		float damping = 0.5f;

		/**
		* REVERB: the size of the room, from a cupboard (0) to a hall (1)
		*/
		float roomSize = 0.5f;

		/**
		* REVERB: how far apart its reflections are heard, from both ears alike (0) to the widest (1)
		*/
		float width = 1.0f;

		/**
		* Returns the settings an effect of this type starts with: as above, and a wet of 0.3 for a reverb, which takes
		* the sound's place as its wet grows
		* @param p_type
		*/
		static AudioEffectSettings For(EAudioEffect p_type);

		/**
		* Returns the settings as the audio engine uses them, each value within its bounds (a value that is not a number
		* taking its type's default)
		*/
		AudioEffectSettings Sanitized() const;
	};
}
