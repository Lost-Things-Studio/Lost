/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstdint>

namespace OvAudio::Settings
{
	/**
	* The effects a bus, or the Master, can put on what plays on it, in the order they are applied
	*/
	enum class EAudioEffect : uint8_t
	{
		LOW_PASS, // Keeps the tones below its frequency: a sound heard through a wall, or under water
		HIGH_PASS, // Keeps the tones above its frequency: a small radio, a telephone
		ECHO, // Repeats the sound after a delay, each repeat quieter
		REVERB // A room's or a cave's reflections, which linger after the sound
	};
}
