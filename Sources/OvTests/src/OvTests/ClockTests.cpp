/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <chrono>
#include <thread>

#include <doctest/doctest.h>

#include <OvTools/Time/Clock.h>

using OvTools::Time::Clock;

namespace
{
	/**
	* A clock past its first update, which only starts it
	*/
	Clock Start()
	{
		Clock clock;
		clock.Update();
		return clock;
	}

	void Wait(int p_milliseconds)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(p_milliseconds));
	}
}

TEST_SUITE("Clock")
{
	TEST_CASE("a frame reports the time it took, up to the longest step")
	{
		auto clock = Start();
		Wait(5);
		clock.Update();
		CHECK(clock.GetDeltaTimeUnscaled() >= 0.005f);

		clock.SetMaxDeltaTime(0.002f);
		Wait(5);
		clock.Update();
		CHECK(clock.GetDeltaTimeUnscaled() == 0.002f);
	}

	TEST_CASE("with a fixed step, every frame reports it, whatever the time it took")
	{
		auto clock = Start();
		clock.SetFixedDeltaTime(0.02f);

		for (const int milliseconds : { 0, 40 })
		{
			Wait(milliseconds);
			clock.Update();
			CHECK(clock.GetDeltaTimeUnscaled() == 0.02f);
		}

		CHECK(clock.GetTimeSinceStart() == doctest::Approx(0.04f));

		// The time scale and the longest step still apply
		clock.SetTimeScale(0.5f);
		CHECK(clock.GetDeltaTime() == doctest::Approx(0.01f));
		clock.SetMaxDeltaTime(0.01f);
		clock.Update();
		CHECK(clock.GetDeltaTimeUnscaled() == 0.01f);

		// 0 goes back to the time a frame took
		clock.SetMaxDeltaTime(1.0f);
		clock.SetFixedDeltaTime(0.0f);
		Wait(30);
		clock.Update();
		CHECK(clock.GetDeltaTimeUnscaled() >= 0.03f);
	}
}
