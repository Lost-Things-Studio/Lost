/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include <sol/sol.hpp>

#include <OvCore/Helpers/BoxSet.h>
#include <OvCore/Scripting/Lua/LuaApi.h>

using OvCore::Helpers::BoxSet;
using OvMaths::FQuaternion;
using OvMaths::FVector3;

namespace
{
	const FVector3 kOrigin{ 0.0f, 0.0f, 0.0f };
	const FVector3 kLeft{ 1.0f, 0.0f, 0.0f };
	const FVector3 kHalf{ 0.5f, 0.5f, 0.5f };

	// A box, as it is in the world, asked in the plainest way
	struct PlainBox
	{
		FVector3 center;
		FQuaternion rotation;
		FVector3 halfExtents;

		float GetGap(const FVector3& p_point) const
		{
			const FVector3 point = FQuaternion::RotatePoint(p_point - center, FQuaternion::Inverse(rotation));
			const FVector3 out{ std::abs(point.x) - halfExtents.x, std::abs(point.y) - halfExtents.y, std::abs(point.z) - halfExtents.z };
			const FVector3 outside{ std::max(out.x, 0.0f), std::max(out.y, 0.0f), std::max(out.z, 0.0f) };
			const float most = std::max({ out.x, out.y, out.z });

			return most <= 0.0f ? most : FVector3::Length(outside);
		}
	};

	// Twelve boxes here and there in three groups that are turned and placed, and the same ones as they are in the world
	struct Crowd
	{
		std::mt19937 random{ 7 };
		BoxSet set;
		std::vector<PlainBox> boxes;

		float Next(float p_low, float p_high)
		{
			return p_low + (p_high - p_low) * static_cast<float>(random() % 10001) / 10000.0f;
		}

		FVector3 NextVector(float p_most)
		{
			const float x = Next(-p_most, p_most);
			const float y = Next(-p_most, p_most);
			return { x, y, Next(-p_most, p_most) };
		}

		Crowd()
		{
			for (uint32_t group = 0; group < 3; ++group)
			{
				const FVector3 position = NextVector(0.3f);
				const FQuaternion rotation(NextVector(90.0f));

				for (int box = 0; box < 4; ++box)
				{
					const FVector3 center = NextVector(0.5f);
					const FQuaternion turn(NextVector(90.0f));
					const FVector3 halves = NextVector(0.1f) + FVector3{ 0.15f, 0.15f, 0.15f };

					set.Add(group, center, turn, halves);
					boxes.push_back({ position + FQuaternion::RotatePoint(center, rotation), rotation * turn, halves });
				}

				set.Place(group, position, rotation);
			}
		}

		float GetGap(const FVector3& p_point) const
		{
			float least = std::numeric_limits<float>::max();
			for (const PlainBox& box : boxes)
				least = std::min(least, box.GetGap(p_point));
			return least;
		}
	};

	struct LuaState
	{
		sol::state lua;

		LuaState()
		{
			OvCore::Scripting::LuaApi::OpenLibraries(lua);
			OvCore::Scripting::LuaApi::Bind(lua);
		}

		// What is wrong with a script, or nothing
		std::string Run(const std::string& p_script)
		{
			const auto result = lua.safe_script(p_script, sol::script_pass_on_error);

			if (result.valid())
			{
				return {};
			}

			const sol::error error = result;
			return error.what();
		}
	};
}

TEST_SUITE("Box set")
{
	TEST_CASE("without a box, nothing is in the way")
	{
		BoxSet set;
		CHECK(set.GetDepth(kOrigin, kLeft, 1.0f) == 0.0f);
		CHECK(set.GetWayOut(kOrigin, 1.0f, kLeft) == 0.0f);

		set.Place(2, kOrigin, FQuaternion::Identity);
		CHECK(set.GetDepth(kOrigin, kLeft, 1.0f) == 0.0f);
		CHECK(set.GetWayOut(kOrigin, 1.0f, kLeft) == 0.0f);
	}

	TEST_CASE("a limb is as deep in a box as its nearest point is")
	{
		BoxSet set;
		set.Add(0, { 0.0f, 2.0f, 0.0f }, FQuaternion::Identity, kHalf);

		// Over it, with its middle then its end 0.1 m from the top, and a ball, whose ends are at one place
		CHECK(set.GetDepth({ -3.0f, 2.6f, 0.0f }, { 3.0f, 2.6f, 0.0f }, 0.25f) == doctest::Approx(0.15f));
		CHECK(set.GetDepth({ 0.0f, 4.0f, 0.0f }, { 0.0f, 2.6f, 0.0f }, 0.25f) == doctest::Approx(0.15f));
		CHECK(set.GetDepth({ 0.0f, 2.6f, 0.0f }, { 0.0f, 4.0f, 0.0f }, 0.25f) == doctest::Approx(0.15f));
		CHECK(set.GetDepth({ 0.0f, 2.6f, 0.0f }, { 0.0f, 2.6f, 0.0f }, 0.25f) == doctest::Approx(0.15f));

		// Its axis through the middle of it
		CHECK(set.GetDepth({ -3.0f, 2.0f, 0.0f }, { 3.0f, 2.0f, 0.0f }, 0.25f) == doctest::Approx(0.75f).epsilon(0.001));

		// By a corner, where a box that is larger by its radius would have it
		CHECK(set.GetDepth({ -0.7f, 2.7f, -3.0f }, { -0.7f, 2.7f, 3.0f }, 0.25f) == 0.0f);
		CHECK(set.GetDepth({ -0.7f, 2.7f, -3.0f }, { -0.7f, 2.7f, 3.0f }, 0.3f) == doctest::Approx(0.3f - 0.2f * std::sqrt(2.0f)));
	}

	TEST_CASE("a ball goes out of a box by the way it is told")
	{
		BoxSet set;
		set.Add(0, { 0.0f, 2.0f, 0.0f }, FQuaternion::Identity, kHalf);

		const FVector3 inside{ 0.2f, 2.0f, 0.0f };
		CHECK(set.GetWayOut(inside, 0.1f, kLeft) == doctest::Approx(0.4f).epsilon(0.001));
		CHECK(set.GetWayOut(inside, 0.1f, kLeft * -1.0f) == doctest::Approx(0.8f).epsilon(0.001));
		CHECK(set.GetWayOut(inside, 0.1f, { 0.0f, 1.0f, 0.0f }) == doctest::Approx(0.6f).epsilon(0.001));

		// Across the edge over it: it is round there
		CHECK(set.GetWayOut({ 0.4f, 2.58f, 0.0f }, 0.1f, kLeft) == doctest::Approx(0.16f).epsilon(0.001));

		// Beside it, one that would go through it stays where it is
		CHECK(set.GetWayOut({ -0.7f, 2.0f, 0.0f }, 0.1f, kLeft) == 0.0f);
		CHECK(set.GetWayOut({ -0.58f, 2.58f, 0.0f }, 0.1f, kLeft) == 0.0f);
	}

	TEST_CASE("a ball that comes out of a box into another one goes on, in whatever order they were added")
	{
		const std::initializer_list<std::pair<float, uint32_t>> there[] = {
			{ { 0.0f, 0 }, { 0.9f, 0 }, { 1.8f, 0 } },
			{ { 1.8f, 0 }, { 0.9f, 0 }, { 0.0f, 0 } },
			{ { 1.8f, 0 }, { 0.9f, 1 }, { 0.0f, 2 } },
			{ { 0.0f, 2 }, { 1.8f, 1 }, { 0.9f, 0 } }
		};

		for (const auto& boxes : there)
		{
			BoxSet set;
			set.Add(0, { 4.0f, 0.0f, 0.0f }, FQuaternion::Identity, kHalf); // further, which it does not come to
			for (const auto& [at, group] : boxes)
				set.Add(group, { at, 0.0f, 0.0f }, FQuaternion::Identity, kHalf);

			CHECK(set.GetWayOut(kOrigin, 0.1f, kLeft) == doctest::Approx(2.4f).epsilon(0.001));
		}
	}

	TEST_CASE("the boxes of a group go with it, whenever they were added")
	{
		BoxSet set;
		set.Add(1, { 1.0f, 0.0f, 0.0f }, FQuaternion::Identity, { 0.1f, 0.2f, 0.3f });
		set.Place(1, { 0.0f, 5.0f, 0.0f }, FQuaternion(FVector3{ 0.0f, 0.0f, 90.0f }));
		set.Add(1, { 2.0f, 0.0f, 0.0f }, FQuaternion(FVector3{ 0.0f, 0.0f, 90.0f }), { 0.1f, 0.2f, 0.3f });

		// Turned by a quarter, what was to its left is over it: the first is 0.2 wide, and the second, turned once more, 0.1
		CHECK(set.GetDepth({ -3.0f, 6.0f, 0.0f }, { 3.0f, 6.0f, 0.0f }, 0.1f) == doctest::Approx(0.2f));
		CHECK(set.GetDepth({ 0.25f, 6.0f, -3.0f }, { 0.25f, 6.0f, 3.0f }, 0.1f) == doctest::Approx(0.05f));
		CHECK(set.GetDepth({ 0.15f, 7.0f, -3.0f }, { 0.15f, 7.0f, 3.0f }, 0.1f) == doctest::Approx(0.05f));
		CHECK(set.GetDepth({ 1.0f, 0.0f, -3.0f }, { 1.0f, 0.0f, 3.0f }, 0.1f) == 0.0f);
	}

	TEST_CASE("it tells what one finds point by point")
	{
		constexpr int kPoints = 2000;

		Crowd crowd;
		int deep = 0;
		int out = 0;

		for (int turn = 0; turn < 300; ++turn)
		{
			const FVector3 from = crowd.NextVector(0.6f);
			const FVector3 to = crowd.NextVector(1.0f);
			const FVector3 way = FVector3::Normalize(to);
			const float radius = crowd.Next(0.01f, 0.1f);

			float gap = crowd.GetGap(from);
			for (int point = 1; point <= kPoints; ++point)
				gap = std::min(gap, crowd.GetGap(from + (to - from) * (static_cast<float>(point) / kPoints)));

			const float depth = crowd.set.GetDepth(from, to, radius);
			const float goes = crowd.set.GetWayOut(from, radius, way);

			CAPTURE(turn);
			CHECK(std::abs(depth - std::max(radius - gap, 0.0f)) < 0.001f);
			deep += depth > 0.0f ? 1 : 0;

			// It is out where it goes, and in all along the way there
			CHECK(crowd.GetGap(from + way * goes) > radius - 0.00001f);
			for (float share = 0.0f; share < 1.0f && goes > 0.0f; share += 0.05f)
				CHECK(crowd.GetGap(from + way * (goes * share)) < radius);
			out += goes > 0.0f ? 1 : 0;
		}

		CHECK(deep > 100);
		CHECK(out > 50);
	}

	TEST_CASE("a script has its own, with groups from 1")
	{
		LuaState state;

		CHECK(state.Run(R"(
			local oSet	= BoxSet.new()
			local vHalf	= Vector3.new(0.5, 0.5, 0.5)
			local qTurn	= Quaternion.new(0, 0, 0, 1)

			oSet:Add(Vector3.new(0, 0, 0), vHalf)
			oSet:Add(Vector3.new(0, 0, 0), Vector3.new(0.1, 1, 1), nil, 3)
			oSet:Add(Vector3.new(10, 0, 0), Vector3.new(0.1, 1, 1), Quaternion.new(Vector3.new(0, 0, 90)), 1024)
			oSet:Place(3, Vector3.new(0, 5, 0), qTurn)

			nFirst	= oSet:GetWayOut(Vector3.new(0, 0, 0), 0.1, Vector3.new(3, 0, 0))
			nThird	= oSet:GetWayOut(Vector3.new(0, 5, 0), 0.1, Vector3.new(-3, 0, 0))
			nLast	= oSet:GetDepth(Vector3.new(9.2, 0, -5), Vector3.new(9.2, 0, 5), 0.1)

			oSet:Place(1, Vector3.new(0, -5, 0), qTurn)
			nMoved	= oSet:GetWayOut(Vector3.new(0, -5, 0), 0.1, Vector3.new(3, 0, 0))
		)") == "");

		CHECK(state.lua["nFirst"].get<float>() == doctest::Approx(0.6f).epsilon(0.001));
		CHECK(state.lua["nThird"].get<float>() == doctest::Approx(0.2f).epsilon(0.001));
		CHECK(state.lua["nLast"].get<float>() == doctest::Approx(0.2f).epsilon(0.001));
		CHECK(state.lua["nMoved"].get<float>() == doctest::Approx(0.6f).epsilon(0.001));
	}

	TEST_CASE("a script is told what is wrong with what it asks")
	{
		LuaState state;

		REQUIRE(state.Run("oSet, vAt = BoxSet.new(), Vector3.new(1, 1, 1)") == "");

		for (const auto& [script, expected] : std::initializer_list<std::pair<std::string, std::string>>{
			{ "oSet:Add(vAt, vAt, nil, 0)", "BoxSet:Add: a group is a whole number from 1 to 1024" },
			{ "oSet:Add(vAt, vAt, nil, 1.5)", "BoxSet:Add: a group is a whole number from 1 to 1024" },
			{ "oSet:Place(1025, vAt, Quaternion.new(0, 0, 0, 1))", "BoxSet:Place: a group is a whole number from 1 to 1024" },
			{ "oSet:GetWayOut(vAt, 1, Vector3.new(0, 0, 0))", "BoxSet:GetWayOut: the direction has no length" } })
		{
			CAPTURE(script);

			const std::string said = state.Run(script);
			CAPTURE(said);
			CHECK(said.find(expected) != std::string::npos);
		}
	}
}
