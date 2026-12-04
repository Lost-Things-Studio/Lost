/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include <OvCore/Scripting/Lua/LuaComponentRef.h>

#include <OvAudio/Core/AudioEngine.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvMaths/FVector3.h>

namespace
{
	using OvAudio::Core::AudioEngine;
	using OvAudio::Settings::AudioEffectSettings;
	using OvAudio::Settings::EAttenuationModel;
	using OvAudio::Settings::EAudioEffect;

	AudioEngine& Engine()
	{
		return OVSERVICE(AudioEngine);
	}

	void CheckBus(const char* p_function, const std::string& p_bus)
	{
		if (!Engine().HasBus(p_bus))
		{
			throw sol::error(std::format("Audio.{}: no bus '{}' (Master, or one of the project's audio_buses)", p_function, p_bus));
		}
	}

	float ReadNumber(const char* p_function, const std::string& p_name, const sol::object& p_value)
	{
		if (p_value.get_type() != sol::type::number || !std::isfinite(p_value.as<double>()))
		{
			throw sol::error(std::format("Audio.{}: '{}' must be a number", p_function, p_name));
		}

		return p_value.as<float>();
	}

	/**
	* The options given to PlayOneShot, over the defaults: a key it does not know raises an error, a misspelt key would
	* otherwise be silently dropped
	*/
	OvAudio::Core::OneShotSettings ReadOneShotSettings(const sol::optional<sol::table>& p_table)
	{
		constexpr const char* kFunction = "PlayOneShot";
		OvAudio::Core::OneShotSettings settings;

		if (!p_table)
		{
			return settings;
		}

		for (const auto& [key, value] : *p_table)
		{
			const std::string name = key.is<std::string>() ? key.as<std::string>() : std::string{};

			if (name == "position")
			{
				if (!value.is<OvMaths::FVector3>())
				{
					throw sol::error("Audio.PlayOneShot: 'position' must be a Vector3");
				}
				settings.position = value.as<OvMaths::FVector3>();
			}
			else if (name == "bus")
			{
				if (value.get_type() != sol::type::string)
				{
					throw sol::error("Audio.PlayOneShot: 'bus' must be a bus name");
				}
				settings.bus = value.as<std::string>();
				CheckBus(kFunction, settings.bus);
			}
			else if (name == "attenuation")
			{
				const float model = ReadNumber(kFunction, name, value);
				if (model != std::floor(model) || model < 0.0f || model > static_cast<float>(EAttenuationModel::EXPONENTIAL_DISTANCE))
				{
					throw sol::error("Audio.PlayOneShot: 'attenuation' must be an AttenuationModel");
				}
				settings.attenuation.model = static_cast<EAttenuationModel>(static_cast<int>(model));
			}
			else if (name == "distanceDelay")
			{
				if (value.get_type() != sol::type::boolean)
				{
					throw sol::error("Audio.PlayOneShot: 'distanceDelay' must be a boolean");
				}
				settings.distanceDelay = value.as<bool>();
			}
			else if (name == "dopplerFactor") settings.dopplerFactor = ReadNumber(kFunction, name, value);
			else if (name == "volume") settings.volume = ReadNumber(kFunction, name, value);
			else if (name == "pan") settings.pan = ReadNumber(kFunction, name, value);
			else if (name == "pitch") settings.pitch = ReadNumber(kFunction, name, value);
			else if (name == "pitchVariation") settings.pitchVariation = ReadNumber(kFunction, name, value);
			else if (name == "minDistance") settings.attenuation.minDistance = ReadNumber(kFunction, name, value);
			else if (name == "maxDistance") settings.attenuation.maxDistance = ReadNumber(kFunction, name, value);
			else if (name == "rolloff") settings.attenuation.rolloff = ReadNumber(kFunction, name, value);
			else
			{
				throw sol::error(std::format(
					"Audio.PlayOneShot: unknown option '{}' (position, volume, pan, pitch, pitchVariation, bus, attenuation, minDistance, maxDistance, rolloff, dopplerFactor, distanceDelay)",
					name
				));
			}
		}

		return settings;
	}

	EAudioEffect CheckEffect(const char* p_function, EAudioEffect p_effect)
	{
		if (static_cast<int>(p_effect) < 0 || p_effect > EAudioEffect::REVERB)
		{
			throw sol::error(std::format("Audio.{}: an effect is an AudioEffect", p_function));
		}

		return p_effect;
	}

	/**
	* The values each type of effect reads, by their names in Lua
	*/
	std::vector<std::pair<const char*, float AudioEffectSettings::*>> EffectValues(EAudioEffect p_effect)
	{
		switch (p_effect)
		{
		case EAudioEffect::LOW_PASS:
		case EAudioEffect::HIGH_PASS:
			return { { "wet", &AudioEffectSettings::wet }, { "frequency", &AudioEffectSettings::frequency }, { "resonance", &AudioEffectSettings::resonance } };
		case EAudioEffect::ECHO:
			return { { "wet", &AudioEffectSettings::wet }, { "delay", &AudioEffectSettings::delay }, { "decay", &AudioEffectSettings::decay }, { "damping", &AudioEffectSettings::damping } };
		default:
			return { { "wet", &AudioEffectSettings::wet }, { "roomSize", &AudioEffectSettings::roomSize }, { "damping", &AudioEffectSettings::damping }, { "width", &AudioEffectSettings::width } };
		}
	}

	/**
	* The options given to SetEffect, over the effect's settings if the bus has one of its type, its type's defaults
	* otherwise: a key the type does not read raises an error
	*/
	AudioEffectSettings ReadEffectSettings(const std::string& p_bus, EAudioEffect p_effect, const sol::optional<sol::table>& p_table)
	{
		constexpr const char* kFunction = "SetEffect";
		AudioEffectSettings settings = Engine().GetEffect(p_bus, p_effect).value_or(AudioEffectSettings::For(p_effect));
		const auto values = EffectValues(p_effect);

		if (!p_table)
		{
			return settings;
		}

		for (const auto& [key, value] : *p_table)
		{
			const std::string name = key.is<std::string>() ? key.as<std::string>() : std::string{};
			const auto found = std::ranges::find_if(values, [&name](const auto& p_value) { return name == p_value.first; });

			if (found == values.end())
			{
				std::string known;
				for (const auto& [valueName, member] : values)
				{
					known += (known.empty() ? "" : ", ") + std::string(valueName);
				}

				throw sol::error(std::format("Audio.SetEffect: this effect has no option '{}' ({})", name, known));
			}

			settings.*(found->second) = ReadNumber(kFunction, name, value);
		}

		return settings;
	}
}

void BindLuaAudio(sol::state& p_luaState)
{
	p_luaState.new_enum<EAudioEffect>("AudioEffect", {
		{ "LOW_PASS", EAudioEffect::LOW_PASS },
		{ "HIGH_PASS", EAudioEffect::HIGH_PASS },
		{ "ECHO", EAudioEffect::ECHO },
		{ "REVERB", EAudioEffect::REVERB }
	});

	p_luaState.create_named_table("Audio",
		"GetDriver", []() { return std::string(Engine().GetDriverName()); },
		"GetVoiceCount", []() { return Engine().GetVoiceCount(); },
		"GetBuses", [](sol::this_state p_state)
		{
			sol::state_view lua(p_state);
			sol::table buses = lua.create_table();
			for (const auto& name : Engine().GetBusNames())
			{
				buses.add(name);
			}
			return buses;
		},
		"SetVolume", [](const std::string& p_bus, float p_volume)
		{
			CheckBus("SetVolume", p_bus);
			if (!std::isfinite(p_volume) || p_volume < 0.0f)
			{
				throw sol::error("Audio.SetVolume: a volume is 0 or more");
			}
			Engine().SetVolume(p_bus, p_volume);
		},
		"GetVolume", [](const std::string& p_bus)
		{
			CheckBus("GetVolume", p_bus);
			return Engine().GetVolume(p_bus).value_or(1.0f);
		},
		"SetEffect", [](const std::string& p_bus, EAudioEffect p_effect, sol::optional<sol::table> p_options)
		{
			CheckBus("SetEffect", p_bus);
			CheckEffect("SetEffect", p_effect);
			Engine().SetEffect(p_bus, ReadEffectSettings(p_bus, p_effect, p_options));
		},
		"RemoveEffect", [](const std::string& p_bus, EAudioEffect p_effect)
		{
			CheckBus("RemoveEffect", p_bus);
			Engine().RemoveEffect(p_bus, CheckEffect("RemoveEffect", p_effect));
		},
		"GetEffect", [](const std::string& p_bus, EAudioEffect p_effect, sol::this_state p_state) -> sol::optional<sol::table>
		{
			CheckBus("GetEffect", p_bus);
			const auto settings = Engine().GetEffect(p_bus, CheckEffect("GetEffect", p_effect));

			if (!settings)
			{
				return sol::nullopt;
			}

			sol::state_view lua(p_state);
			sol::table table = lua.create_table();
			for (const auto& [name, member] : EffectValues(p_effect))
			{
				table[name] = (*settings).*member;
			}
			return table;
		},
		"PlayOneShot", [](OvAudio::Resources::Sound* p_sound, sol::optional<sol::table> p_options)
		{
			if (!p_sound)
			{
				throw sol::error("Audio.PlayOneShot: a sound is needed (Resources.GetSound)");
			}

			const auto instance = Engine().PlayOneShot(*p_sound, ReadOneShotSettings(p_options));
			return instance && instance->IsValid();
		}
	);
}
