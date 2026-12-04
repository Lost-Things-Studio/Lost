/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <cmath>
#include <memory>

#include <doctest/doctest.h>

#include <OvAudio/Core/AudioEngine.h>
#include <OvAudio/Data/Motion.h>
#include <OvAudio/Entities/AudioListener.h>
#include <OvAudio/Entities/AudioSource.h>
#include <OvMaths/FTransform.h>
#include <OvTests/AudioTestUtils.h>

using namespace OvTests::Audio;
using OvAudio::Core::OneShotSettings;
using OvAudio::Data::Motion;
using OvAudio::Entities::AudioListener;
using OvAudio::Entities::AudioSource;
using OvAudio::Settings::EAttenuationModel;
using OvMaths::FVector3;

namespace
{
	constexpr float kStep = 1.0f / 60.0f;
	constexpr float kSpeed = AudioEngine::kSpeedOfSound / 10.0f; // A tenth of the speed of sound

	// Slower than a centimetre a second: the smoothing comes ever closer to a speed without reaching it
	bool Still(const FVector3& p_velocity)
	{
		return FVector3::Length(p_velocity) < 0.01f;
	}

	/**
	* A listener at the origin, looking along +Z, and a looping tone in front of it, which does not fade: what is heard
	* of it is its pitch alone
	*/
	struct Scene
	{
		NullEngine null;
		TestSound tone{ Sine(440.0f, 0.5f) };
		OvMaths::FTransform listenerTransform;
		AudioListener listener{ listenerTransform };
		OvMaths::FTransform sourceTransform;
		AudioSource source{ null.engine, sourceTransform };

		Scene()
		{
			source.SetSpatial(true);
			source.SetLooped(true);
			source.SetAttenuationModel(EAttenuationModel::NONE);
			sourceTransform.SetLocalPosition({ 0.0f, 0.0f, 100.0f });
		}

		/**
		* Moves a transform at a velocity for a second of frames, the engine updated at each, so that the smoothed
		* velocity reaches it
		*/
		void Move(OvMaths::FTransform& p_transform, const FVector3& p_velocity)
		{
			for (int frame = 0; frame < 60; ++frame)
			{
				p_transform.SetLocalPosition(p_transform.GetLocalPosition() + p_velocity * kStep);
				null.engine.Update(kStep);
			}
		}

		float Heard()
		{
			return MixFor(null.engine, 0.2f).frequency;
		}
	};
}

TEST_SUITE("Audio movement")
{
	TEST_CASE("a movement is measured frame after frame, smoothed, and a jump is no movement")
	{
		Motion motion;
		CHECK(Still(motion.Track({ 1.0f, 0.0f, 0.0f }, kStep))); // Its first place: still
		CHECK(Still(motion.Track({ 5.0f, 0.0f, 0.0f }, 0.0f))); // No time went by: no movement

		// At 2 metres a second, it is heard over a tenth of a second or so
		FVector3 position{ 5.0f, 0.0f, 0.0f };
		position.z += 2.0f * kStep;
		CHECK(motion.Track(position, kStep).z == doctest::Approx(2.0f * (1.0f - std::exp(-kStep / Motion::kSmoothing))));
		for (int frame = 0; frame < 59; ++frame)
		{
			position.z += 2.0f * kStep;
			motion.Track(position, kStep);
		}
		CHECK(motion.GetVelocity().z == doctest::Approx(2.0f).epsilon(0.001));
		CHECK(motion.GetVelocity().x == doctest::Approx(0.0f));

		// Faster than sound: a teleport, heard as nothing moving
		position.x += 100.0f;
		CHECK(Still(motion.Track(position, kStep)));

		motion.Track(position + FVector3{ 0.0f, 0.0f, 1.0f }, 1.0f);
		CHECK(motion.GetVelocity().z > 0.0f);
		motion.Reset();
		CHECK(Still(motion.GetVelocity()));
		CHECK(Still(motion.Track(position, kStep)));
	}

	TEST_CASE("a sound coming closer is heard higher, one going away lower, as much as its Doppler factor says")
	{
		Scene scene;
		scene.source.Play(*scene.tone.sound);
		CHECK(scene.source.GetDopplerFactor() == 1.0f);
		CHECK(scene.Heard() == Near(440.0f, 0.01));

		// Coming closer at a tenth of the speed of sound: f * c / (c - v)
		scene.Move(scene.sourceTransform, { 0.0f, 0.0f, -kSpeed });
		CHECK(scene.source.GetVelocity().z == doctest::Approx(-kSpeed).epsilon(0.001));
		CHECK(scene.Heard() == Near(440.0f * 10.0f / 9.0f, 0.01));

		// Going away: f * c / (c + v)
		scene.Move(scene.sourceTransform, { 0.0f, 0.0f, kSpeed });
		CHECK(scene.Heard() == Near(440.0f * 10.0f / 11.0f, 0.01));

		// Going by sideways, at its closest: neither closer nor further. Put in place in a step of 0, which moves nothing
		scene.sourceTransform.SetLocalPosition({ 0.0f, -kSpeed, 100.0f });
		scene.null.engine.Update(0.0f);
		scene.Move(scene.sourceTransform, { 0.0f, kSpeed, 0.0f });
		CHECK(scene.sourceTransform.GetLocalPosition().y == doctest::Approx(0.0f).epsilon(0.001));
		CHECK(scene.Heard() == Near(440.0f, 0.01));

		// Still again, its own pitch
		scene.Move(scene.sourceTransform, FVector3::Zero);
		CHECK(Still(scene.source.GetVelocity()));
		CHECK(scene.Heard() == Near(440.0f, 0.01));

		// The listener coming closer: f * (c + v) / c
		scene.Move(scene.listenerTransform, { 0.0f, 0.0f, kSpeed });
		CHECK(scene.null.engine.GetListenerVelocity().z == doctest::Approx(kSpeed).epsilon(0.001));
		CHECK(scene.Heard() == Near(440.0f * 1.1f, 0.01));
		scene.Move(scene.listenerTransform, FVector3::Zero);

		// A factor of 2 as if twice as fast, 0 for no effect, on the sound playing
		scene.source.SetDopplerFactor(2.0f);
		scene.Move(scene.sourceTransform, { 0.0f, 0.0f, -kSpeed });
		CHECK(scene.Heard() == Near(440.0f * 10.0f / 8.0f, 0.01));
		scene.source.SetDopplerFactor(0.0f);
		scene.null.engine.Update(kStep);
		CHECK(scene.Heard() == Near(440.0f, 0.01));

		// Not below 0, nor anything but a number
		scene.source.SetDopplerFactor(-3.0f);
		CHECK(scene.source.GetDopplerFactor() == 0.0f);
		scene.source.SetDopplerFactor(NAN);
		CHECK(scene.source.GetDopplerFactor() == 1.0f);
	}

	TEST_CASE("the pitch stays within three times its own, and a jump is not heard as a movement")
	{
		Scene scene;
		scene.sourceTransform.SetLocalPosition({ 0.0f, 0.0f, 1000.0f });
		scene.source.Play(*scene.tone.sound);

		// Coming at 300 metres a second, held at half the speed of sound: twice as high
		scene.Move(scene.sourceTransform, { 0.0f, 0.0f, -300.0f });
		CHECK(scene.Heard() == Near(880.0f, 0.01));
		scene.Move(scene.sourceTransform, FVector3::Zero);

		// Sent 800 metres away in a frame: a teleport, its pitch its own
		scene.sourceTransform.SetLocalPosition({ 0.0f, 0.0f, 1500.0f });
		scene.null.engine.Update(kStep);
		CHECK(Still(scene.source.GetVelocity()));
		CHECK(scene.Heard() == Near(440.0f, 0.01));
	}

	TEST_CASE("a sound played once by a moving source moves with it, at its velocity")
	{
		Scene scene;
		scene.source.SetLooped(false);
		scene.Move(scene.sourceTransform, { 0.0f, 0.0f, -kSpeed });

		TestSound longer(Sine(440.0f, 2.0f));
		scene.source.PlayOneShot(*longer.sound);
		CHECK(scene.Heard() == Near(440.0f * 10.0f / 9.0f, 0.01));

		// And as the source stops
		scene.Move(scene.sourceTransform, FVector3::Zero);
		CHECK(scene.Heard() == Near(440.0f, 0.01));
	}

	TEST_CASE("another listener starts still: going from one camera to the next is no movement")
	{
		Scene scene;
		scene.Move(scene.listenerTransform, { kSpeed, 0.0f, 0.0f });
		CHECK(scene.null.engine.GetListenerVelocity().x == doctest::Approx(kSpeed).epsilon(0.001));

		// A camera far from the first: the last created hears
		OvMaths::FTransform otherTransform;
		otherTransform.SetLocalPosition({ 0.0f, 50.0f, 0.0f });
		auto other = std::make_unique<AudioListener>(otherTransform);
		scene.null.engine.Update(kStep);
		CHECK(Still(scene.null.engine.GetListenerVelocity()));
		CHECK(scene.null.engine.GetListenerPosition().y == doctest::Approx(50.0f));

		// Gone, the first hears again, from still
		other.reset();
		scene.null.engine.Update(kStep);
		CHECK(Still(scene.null.engine.GetListenerVelocity()));
		CHECK(scene.null.engine.GetListenerPosition().x == doctest::Approx(kSpeed));
	}

	TEST_CASE("a far sound starts as late as it takes to come to the listener, when its source says so")
	{
		Scene scene;
		scene.null.engine.SetBuses({ "Effects" });
		CHECK_FALSE(scene.source.HasDistanceDelay());

		// 343 metres away: a second late
		scene.sourceTransform.SetLocalPosition({ 0.0f, 0.0f, AudioEngine::kSpeedOfSound });
		scene.null.engine.Update(0.0f);
		CHECK(scene.null.engine.GetTravelTime(scene.sourceTransform.GetWorldPosition()) == doctest::Approx(1.0f));

		scene.source.SetDistanceDelay(true);
		scene.source.Play(*scene.tone.sound);
		CHECK(Loudness(MixFor(scene.null.engine, 0.95f)) < 1e-4f);
		MixFor(scene.null.engine, 0.1f);
		const Mixed heard = MixFor(scene.null.engine, 0.1f);
		CHECK(Loudness(heard) > 0.1f);
		CHECK(heard.frequency == Near(440.0f, 0.02));

		// Moved to another bus as it plays, it goes on where it was, not as late again
		scene.source.SetBus("Effects");
		CHECK(Loudness(MixFor(scene.null.engine, 0.1f)) > 0.1f);

		// Without the delay, at once
		scene.source.SetDistanceDelay(false);
		scene.source.Play(*scene.tone.sound);
		CHECK(Loudness(MixFor(scene.null.engine, 0.1f)) > 0.1f);
	}

	TEST_CASE("a sound played once in the world can start as late as it takes to come to the listener")
	{
		Scene scene;
		OneShotSettings settings;
		settings.position = FVector3{ 0.0f, 0.0f, AudioEngine::kSpeedOfSound / 2.0f };
		settings.attenuation.model = EAttenuationModel::NONE;

		settings.distanceDelay = true;
		REQUIRE(scene.null.engine.PlayOneShot(*scene.tone.sound, settings) != nullptr);
		CHECK(Loudness(MixFor(scene.null.engine, 0.45f)) < 1e-4f);
		MixFor(scene.null.engine, 0.1f);
		CHECK(Loudness(MixFor(scene.null.engine, 0.1f)) > 0.1f);
		scene.null.engine.StopOneShots();

		settings.distanceDelay = false;
		REQUIRE(scene.null.engine.PlayOneShot(*scene.tone.sound, settings) != nullptr);
		CHECK(Loudness(MixFor(scene.null.engine, 0.1f)) > 0.1f);
	}
}
