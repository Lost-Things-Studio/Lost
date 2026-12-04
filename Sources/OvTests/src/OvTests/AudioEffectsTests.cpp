/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <cmath>
#include <string>

#include <doctest/doctest.h>
#include <sol/sol.hpp>

#include <OvAudio/Core/AudioEngine.h>
#include <OvAudio/Entities/AudioSource.h>
#include <OvAudio/Settings/AudioEffectSettings.h>
#include <OvCore/Global/ServiceLocator.h>
#include <OvCore/Scripting/Lua/LuaApi.h>
#include <OvTests/AudioTestUtils.h>

using namespace OvTests::Audio;
using OvAudio::Entities::AudioSource;
using OvAudio::Settings::AudioEffectSettings;
using OvAudio::Settings::EAudioEffect;

namespace
{
	/**
	* An engine on the null driver with two buses, and a flat source on "Effects"
	*/
	struct Mixer
	{
		NullEngine null;
		AudioSource source{ null.engine };

		Mixer()
		{
			null.engine.SetBuses({ "Music", "Effects" });
			source.SetBus("Effects");
		}

		/**
		* The loudness of a sound looped on the source, once a filter settled on it
		*/
		float LoudnessOf(const Sound& p_sound)
		{
			source.SetLooped(true);
			source.Play(p_sound);
			MixFor(null.engine, 0.05f);
			return Loudness(MixFor(null.engine, 0.2f));
		}
	};

	AudioEffectSettings Pass(EAudioEffect p_type, float p_frequency, float p_wet = 1.0f)
	{
		auto settings = AudioEffectSettings::For(p_type);
		settings.frequency = p_frequency;
		settings.wet = p_wet;
		return settings;
	}

	sol::state BoundState()
	{
		sol::state state;
		OvCore::Scripting::LuaApi::OpenLibraries(state);
		OvCore::Scripting::LuaApi::Bind(state);
		return state;
	}
}

TEST_SUITE("Audio effects")
{
	TEST_CASE("a low pass keeps the low tones, a high pass the high ones, as much as their wet says")
	{
		Mixer mixer;
		TestSound low(Sine(200.0f, 0.5f));
		TestSound high(Sine(5000.0f, 0.5f));
		const float dryLow = mixer.LoudnessOf(*low.sound);
		const float dryHigh = mixer.LoudnessOf(*high.sound);
		REQUIRE(dryLow > 0.1f);
		REQUIRE(dryHigh > 0.1f);

		REQUIRE(mixer.null.engine.SetEffect("Effects", Pass(EAudioEffect::LOW_PASS, 1000.0f)));
		CHECK(mixer.LoudnessOf(*high.sound) < dryHigh * 0.1f);
		CHECK(mixer.LoudnessOf(*low.sound) == Near(dryLow, 0.05));

		// Half wet: half the sound as it was, half filtered away
		REQUIRE(mixer.null.engine.SetEffect("Effects", Pass(EAudioEffect::LOW_PASS, 1000.0f, 0.5f)));
		CHECK(mixer.LoudnessOf(*high.sound) == Near(dryHigh * 0.5f, 0.1));
		REQUIRE(mixer.null.engine.SetEffect("Effects", Pass(EAudioEffect::LOW_PASS, 1000.0f, 0.0f)));
		CHECK(mixer.LoudnessOf(*high.sound) == Near(dryHigh, 0.03));
		mixer.null.engine.RemoveEffect("Effects", EAudioEffect::LOW_PASS);

		REQUIRE(mixer.null.engine.SetEffect("Effects", Pass(EAudioEffect::HIGH_PASS, 1000.0f)));
		CHECK(mixer.LoudnessOf(*low.sound) < dryLow * 0.1f);
		CHECK(mixer.LoudnessOf(*high.sound) == Near(dryHigh, 0.05));

		// Only on its bus: the same sound on another is left alone
		mixer.source.SetBus("Music");
		CHECK(mixer.LoudnessOf(*low.sound) == Near(dryLow, 0.03));
	}

	TEST_CASE("an effect set again changes at once, one taken off leaves the sound as it was")
	{
		Mixer mixer;
		TestSound high(Sine(5000.0f, 0.5f));
		const float dry = mixer.LoudnessOf(*high.sound);

		REQUIRE(mixer.null.engine.SetEffect("Effects", Pass(EAudioEffect::LOW_PASS, 1000.0f)));
		CHECK(mixer.LoudnessOf(*high.sound) < dry * 0.1f);

		// The sound playing hears the new frequency, without being played again
		REQUIRE(mixer.null.engine.SetEffect("Effects", Pass(EAudioEffect::LOW_PASS, 15000.0f)));
		MixFor(mixer.null.engine, 0.05f);
		CHECK(Loudness(MixFor(mixer.null.engine, 0.2f)) == Near(dry, 0.06));
		REQUIRE(mixer.null.engine.GetEffect("Effects", EAudioEffect::LOW_PASS).has_value());
		CHECK(mixer.null.engine.GetEffect("Effects", EAudioEffect::LOW_PASS)->frequency == 15000.0f);

		REQUIRE(mixer.null.engine.SetEffect("Effects", Pass(EAudioEffect::LOW_PASS, 1000.0f)));
		CHECK(mixer.null.engine.RemoveEffect("Effects", EAudioEffect::LOW_PASS));
		CHECK_FALSE(mixer.null.engine.GetEffect("Effects", EAudioEffect::LOW_PASS).has_value());
		CHECK(mixer.LoudnessOf(*high.sound) == Near(dry, 0.03));
		CHECK(mixer.null.engine.RemoveEffect("Effects", EAudioEffect::LOW_PASS)); // Taken off twice: nothing to do

		// No such bus
		CHECK_FALSE(mixer.null.engine.SetEffect("Nope", Pass(EAudioEffect::LOW_PASS, 1000.0f)));
		CHECK_FALSE(mixer.null.engine.RemoveEffect("Nope", EAudioEffect::LOW_PASS));
		CHECK_FALSE(mixer.null.engine.GetEffect("Nope", EAudioEffect::LOW_PASS).has_value());
	}

	TEST_CASE("the Master's effects reach every sound")
	{
		Mixer mixer;
		TestSound high(Sine(5000.0f, 0.5f));
		const float dry = mixer.LoudnessOf(*high.sound);

		REQUIRE(mixer.null.engine.SetEffect("Master", Pass(EAudioEffect::LOW_PASS, 1000.0f)));
		CHECK(mixer.LoudnessOf(*high.sound) < dry * 0.1f);
		mixer.source.SetBus("Master");
		CHECK(mixer.LoudnessOf(*high.sound) < dry * 0.1f);

		mixer.null.engine.RemoveEffect("Master", EAudioEffect::LOW_PASS);
		CHECK(mixer.LoudnessOf(*high.sound) == Near(dry, 0.03));
	}

	TEST_CASE("an echo repeats the sound after its delay, each repeat quieter by its decay")
	{
		Mixer mixer;
		TestSound burst(Sine(440.0f, 0.05f));

		auto echo = AudioEffectSettings::For(EAudioEffect::ECHO);
		echo.delay = 0.2f;
		echo.decay = 0.5f;
		echo.damping = 0.0f;
		REQUIRE(mixer.null.engine.SetEffect("Effects", echo));

		mixer.source.Play(*burst.sound);
		MixFor(mixer.null.engine, 0.01f);
		const float sound = Loudness(MixFor(mixer.null.engine, 0.03f)); // 0.01 to 0.04 s
		MixFor(mixer.null.engine, 0.04f);
		const float between = Loudness(MixFor(mixer.null.engine, 0.1f)); // 0.08 to 0.18 s
		MixFor(mixer.null.engine, 0.03f);
		const float first = Loudness(MixFor(mixer.null.engine, 0.03f)); // 0.21 to 0.24 s
		MixFor(mixer.null.engine, 0.17f);
		const float second = Loudness(MixFor(mixer.null.engine, 0.03f)); // 0.41 to 0.44 s

		REQUIRE(sound > 0.1f);
		CHECK(between < sound * 0.01f);
		CHECK(first == Near(sound * 0.5f, 0.15));
		CHECK(second == Near(sound * 0.25f, 0.15));
	}

	TEST_CASE("a reverb lingers after the sound, as much as its wet says")
	{
		const auto tail = [](float p_wet)
		{
			Mixer mixer;
			TestSound burst(Sine(440.0f, 0.1f));

			if (p_wet >= 0.0f)
			{
				auto reverb = AudioEffectSettings::For(EAudioEffect::REVERB);
				reverb.roomSize = 0.8f;
				reverb.wet = p_wet;
				REQUIRE(mixer.null.engine.SetEffect("Effects", reverb));
			}

			mixer.source.Play(*burst.sound);
			MixFor(mixer.null.engine, 0.15f);
			return Loudness(MixFor(mixer.null.engine, 0.2f)); // 0.15 to 0.35 s, after the sound
		};

		CHECK(tail(-1.0f) < 1e-4f); // No reverb
		CHECK(tail(0.0f) < 1e-4f); // A reverb that is not heard
		CHECK(tail(0.5f) > 0.01f);
		CHECK(tail(1.0f) > tail(0.5f));
	}

	TEST_CASE("the effects go with their buses, and all of them when a game in the editor stops")
	{
		Mixer mixer;
		REQUIRE(mixer.null.engine.SetEffect("Effects", AudioEffectSettings::For(EAudioEffect::REVERB)));
		REQUIRE(mixer.null.engine.SetEffect("Master", AudioEffectSettings::For(EAudioEffect::ECHO)));

		// The same buses keep them
		mixer.null.engine.SetBuses({ "Music", "Effects" });
		CHECK(mixer.null.engine.GetEffect("Effects", EAudioEffect::REVERB).has_value());

		// Other buses start without, the Master keeps its own
		mixer.null.engine.SetBuses({ "Effects", "Voices" });
		CHECK_FALSE(mixer.null.engine.GetEffect("Effects", EAudioEffect::REVERB).has_value());
		CHECK(mixer.null.engine.GetEffect("Master", EAudioEffect::ECHO).has_value());

		REQUIRE(mixer.null.engine.SetEffect("Voices", AudioEffectSettings::For(EAudioEffect::HIGH_PASS)));
		mixer.null.engine.RemoveEffects();
		CHECK_FALSE(mixer.null.engine.GetEffect("Voices", EAudioEffect::HIGH_PASS).has_value());
		CHECK_FALSE(mixer.null.engine.GetEffect("Master", EAudioEffect::ECHO).has_value());
	}

	TEST_CASE("an effect's values are kept within their bounds")
	{
		auto settings = AudioEffectSettings::For(EAudioEffect::ECHO);
		settings.wet = 3.0f;
		settings.frequency = 1e9f;
		settings.resonance = 0.0f;
		settings.delay = 10.0f;
		settings.decay = 1.0f;
		settings.damping = 1.0f;
		settings.roomSize = -1.0f;
		settings.width = NAN;

		const auto sanitized = settings.Sanitized();
		CHECK(sanitized.wet == 1.0f);
		CHECK(sanitized.frequency == 20000.0f);
		CHECK(sanitized.resonance == doctest::Approx(0.1f));
		CHECK(sanitized.delay == 2.0f);
		CHECK(sanitized.decay == doctest::Approx(0.95f));
		CHECK(sanitized.damping == doctest::Approx(0.95f)); // An echo's: a reverb's goes to 1
		CHECK(sanitized.roomSize == 0.0f);
		CHECK(sanitized.width == 1.0f);

		// A reverb starts at a wet of 0.3, which a value that is no number goes back to
		auto reverb = AudioEffectSettings::For(EAudioEffect::REVERB);
		CHECK(reverb.wet == doctest::Approx(0.3f));
		reverb.wet = NAN;
		reverb.damping = 1.0f;
		CHECK(reverb.Sanitized().wet == doctest::Approx(0.3f));
		CHECK(reverb.Sanitized().damping == 1.0f);
		CHECK(AudioEffectSettings::For(EAudioEffect::LOW_PASS).wet == 1.0f);
	}
}

TEST_SUITE("Audio from Lua")
{
	TEST_CASE("a script puts effects on the buses, changes them and takes them off")
	{
		NullEngine null;
		null.engine.SetBuses({ "Music", "Effects" });
		OvCore::Global::ServiceLocator::Provide(null.engine);
		sol::state state = BoundState();

		state.script(R"(
			Audio.SetEffect("Music", AudioEffect.LOW_PASS, { frequency = 800, resonance = 2 })
			lowPass = Audio.GetEffect("Music", AudioEffect.LOW_PASS)

			-- Set again, only what is given changes
			Audio.SetEffect("Music", AudioEffect.LOW_PASS, { wet = 0.5 })
			changed = Audio.GetEffect("Music", AudioEffect.LOW_PASS)

			Audio.SetEffect("Master", AudioEffect.REVERB)
			reverb = Audio.GetEffect("Master", AudioEffect.REVERB)
			Audio.SetEffect("Effects", AudioEffect.ECHO, { delay = 5 })
			echo = Audio.GetEffect("Effects", AudioEffect.ECHO)
			none = Audio.GetEffect("Effects", AudioEffect.REVERB)

			Audio.RemoveEffect("Music", AudioEffect.LOW_PASS)
			removed = Audio.GetEffect("Music", AudioEffect.LOW_PASS)

			local function fails(f) local ok, e = pcall(f) return not ok and tostring(e) or "" end
			noBus = fails(function() Audio.SetEffect("Nope", AudioEffect.ECHO) end)
			wrongOption = fails(function() Audio.SetEffect("Music", AudioEffect.REVERB, { frequency = 100 }) end)
			notNumber = fails(function() Audio.SetEffect("Music", AudioEffect.ECHO, { delay = "long" }) end)
			noEffect = fails(function() Audio.SetEffect("Music", 9) end)
		)");

		CHECK(state["lowPass"]["frequency"].get<float>() == 800.0f);
		CHECK(state["lowPass"]["resonance"].get<float>() == 2.0f);
		CHECK(state["lowPass"]["wet"].get<float>() == 1.0f);
		CHECK_FALSE(state["lowPass"]["roomSize"].valid()); // A low pass does not read it
		CHECK(state["changed"]["frequency"].get<float>() == 800.0f);
		CHECK(state["changed"]["wet"].get<float>() == 0.5f);
		CHECK(state["reverb"]["wet"].get<float>() == doctest::Approx(0.3f));
		CHECK(state["reverb"]["roomSize"].get<float>() == 0.5f);
		CHECK(state["echo"]["delay"].get<float>() == 2.0f); // Within its bounds
		CHECK_FALSE(state["none"].valid());
		CHECK_FALSE(state["removed"].valid());
		CHECK(null.engine.GetEffect("Master", EAudioEffect::REVERB).has_value());

		CHECK(state.get<std::string>("noBus").find("no bus 'Nope'") != std::string::npos);
		CHECK(state.get<std::string>("wrongOption").find("this effect has no option 'frequency' (wet, roomSize, damping, width)") != std::string::npos);
		CHECK(state.get<std::string>("notNumber").find("'delay' must be a number") != std::string::npos);
		CHECK(state.get<std::string>("noEffect").find("an effect is an AudioEffect") != std::string::npos);
	}

	TEST_CASE("a script plays a sound once with a Doppler factor and a delay, and reads a sound's length")
	{
		NullEngine null;
		OvCore::Global::ServiceLocator::Provide(null.engine);
		sol::state state = BoundState();
		TestSound tone(Sine(440.0f, 0.5f));
		state["tone"] = tone.sound;

		state.script(R"(
			played = Audio.PlayOneShot(tone, { position = Vector3.new(0, 0, 171.5), attenuation = AttenuationModel.NONE, distanceDelay = true, dopplerFactor = 0 })
			length, streamed = tone:GetLength(), tone:IsStreamed()
			path = tone:GetPath()
			reference = Sound()
			isReference = type(reference) == "userdata" and reference.path == ""

			local function fails(f) local ok, e = pcall(f) return not ok and tostring(e) or "" end
			wrongDelay = fails(function() Audio.PlayOneShot(tone, { distanceDelay = 1 }) end)
			wrongFactor = fails(function() Audio.PlayOneShot(tone, { dopplerFactor = "none" }) end)
		)");

		CHECK(state.get<bool>("played"));
		CHECK(Loudness(MixFor(null.engine, 0.45f)) < 1e-4f); // Half a second away
		MixFor(null.engine, 0.1f);
		CHECK(Loudness(MixFor(null.engine, 0.1f)) > 0.1f);

		CHECK(state.get<double>("length") == doctest::Approx(0.5));
		CHECK_FALSE(state.get<bool>("streamed"));
		CHECK(state.get<std::string>("path").ends_with("Test.wav"));
		CHECK(state.get<bool>("isReference"));
		CHECK(state.get<std::string>("wrongDelay").find("'distanceDelay' must be a boolean") != std::string::npos);
		CHECK(state.get<std::string>("wrongFactor").find("'dopplerFactor' must be a number") != std::string::npos);
	}
}
