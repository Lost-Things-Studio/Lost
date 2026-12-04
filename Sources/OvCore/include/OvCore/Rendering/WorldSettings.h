/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

namespace OvCore::Rendering
{
	/**
	* The world's weather and daylight, set on a post process stack and carried to every shader by the engine buffer
	* (ubo_Weather and ubo_Sky, see EngineUBO.lofxh). The engine only carries them: what they do is up to the shaders.
	* The wind's clocks are in seconds, and below 0 the shaders take the game time instead. The defaults are a light
	* breeze on a dry day, without snow
	*/
	struct WorldSettings
	{
		float windStrength = 0.45f;
		float windSway = -1.0f;
		float windTravel = -1.0f;
		float wetness = 0.0f;
		float daylight = 1.0f;
		float snow = 0.0f;
		float flash = 0.0f;
		float night = 0.0f;
	};
}
