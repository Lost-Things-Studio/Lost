/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <string>
#include <utility>

#include <doctest/doctest.h>

#include <sol/sol.hpp>

#include <OvCore/Scripting/Lua/LuaRowSolving.h>
#include <OvPhysics/Tools/RowSolver.h>

using OvPhysics::Tools::RowBody;
using OvPhysics::Tools::RowSolver;
using OvPhysics::Tools::RowVelocity;
using OvPhysics::Tools::VelocityRow;

namespace
{
	// 2 kg, and turned as easily about each axis, at 4 rad/s for a newton second a meter away
	constexpr RowBody kBody{ .yields = 0.5, .xx = 4.0, .yy = 4.0, .zz = 4.0 };

	constexpr uint32_t kRounds = 32;

	RowSolver Begin(const RowBody& p_body = kBody)
	{
		RowSolver solver;
		solver.Begin(p_body);
		return solver;
	}

	// What a floor under the middle of the body asks
	VelocityRow Floor(double p_goal = 0.0)
	{
		return { .way = { 0.0, 1.0, 0.0 }, .goal = p_goal };
	}

	void CheckVelocity(const RowVelocity& p_velocity, const std::array<double, 3>& p_linear, const std::array<double, 3>& p_angular = {})
	{
		for (size_t axis = 0; axis < 3; ++axis)
		{
			CAPTURE(axis);
			CHECK(p_velocity.linear[axis] == doctest::Approx(p_linear[axis]));
			CHECK(p_velocity.angular[axis] == doctest::Approx(p_angular[axis]));
		}
	}

	struct LuaState
	{
		sol::state lua;

		LuaState()
		{
			lua.open_libraries(sol::lib::base);
			lua.set_function("Solve", &OvCore::Scripting::SolveRows);
		}

		// What is wrong with a call, or nothing
		std::string Call(const std::string& p_arguments)
		{
			const auto result = lua.safe_script("Solve(" + p_arguments + ")", sol::script_pass_on_error);

			if (result.valid())
			{
				return {};
			}

			const sol::error error = result;
			return error.what();
		}
	};
}

TEST_SUITE("Row solver")
{
	TEST_CASE("without a row, a body goes on as it does")
	{
		const RowVelocity given{ { 1.0, -2.0, 3.0 }, { 0.1, 0.2, 0.3 } };

		CheckVelocity(Begin().Solve(given, kRounds), given.linear, given.angular);
	}

	TEST_CASE("a row takes what is missing of its goal, and nothing from a body that goes faster")
	{
		auto solver = Begin();
		REQUIRE(solver.Add(Floor(0.5)));
		CheckVelocity(solver.Solve({ { 3.0, -2.0, 0.0 } }, 1), { 3.0, 0.5, 0.0 });

		solver = Begin();
		REQUIRE(solver.Add(Floor(0.5)));
		CheckVelocity(solver.Solve({ { 3.0, 2.0, 0.0 } }, 1), { 3.0, 2.0, 0.0 });
	}

	TEST_CASE("a push beside the middle of the mass turns the body as well")
	{
		auto solver = Begin();

		// Half a meter along X from the middle, pushed up: it turns about Z. 1 m/s there takes 1 / (0.5 + 0.5 * 4 * 0.5) Ns
		REQUIRE(solver.Add({ .way = { 0.0, 1.0, 0.0 }, .turn = { 0.0, 0.0, 0.5 }, .goal = 1.0 }));
		CheckVelocity(solver.Solve({}, 1), { 0.0, 0.5 / 1.5, 0.0 }, { 0.0, 0.0, 2.0 / 1.5 });
	}

	TEST_CASE("a body that is turned yields by the whole of its matrix")
	{
		RowBody body = kBody;
		body.xy = 1.0;
		body.xz = 0.5;
		body.yz = 0.25;

		for (size_t axis = 0; axis < 3; ++axis)
		{
			const std::array<std::array<double, 3>, 3> yields{ { { 4.0, 1.0, 0.5 }, { 1.0, 4.0, 0.25 }, { 0.5, 0.25, 4.0 } } };
			VelocityRow row{ .goal = 1.0 };
			row.turn[axis] = 1.0;

			auto solver = Begin(body);
			REQUIRE(solver.Add(row));

			CAPTURE(axis);
			CheckVelocity(solver.Solve({}, 1), {}, { yields[axis][0] / 4.0, yields[axis][1] / 4.0, yields[axis][2] / 4.0 });
		}
	}

	TEST_CASE("rows that act on each other agree once they are gone through enough")
	{
		auto solver = Begin();

		// A plank of a meter on two feet, which falls and turns
		REQUIRE(solver.Add({ .way = { 0.0, 1.0, 0.0 }, .turn = { 0.0, 0.0, 0.5 } }));
		REQUIRE(solver.Add({ .way = { 0.0, 1.0, 0.0 }, .turn = { 0.0, 0.0, -0.5 } }));

		const auto once = solver.Solve({ { 0.0, -1.0, 0.0 }, { 0.0, 0.0, 1.0 } }, 1);
		CHECK(std::abs(once.angular[2]) > 0.1);

		solver = Begin();
		REQUIRE(solver.Add({ .way = { 0.0, 1.0, 0.0 }, .turn = { 0.0, 0.0, 0.5 } }));
		REQUIRE(solver.Add({ .way = { 0.0, 1.0, 0.0 }, .turn = { 0.0, 0.0, -0.5 } }));
		CheckVelocity(solver.Solve({ { 0.0, -1.0, 0.0 }, { 0.0, 0.0, 1.0 } }, kRounds), {});
	}

	TEST_CASE("a friction holds a share of what presses it, either way")
	{
		for (const double way : { 1.0, -1.0 })
		{
			for (const double fast : { 0.5, 3.0 })
			{
				auto solver = Begin();
				REQUIRE(solver.Add(Floor()));
				REQUIRE(solver.Add({ .way = { 1.0, 0.0, 0.0 }, .pressedBy = 0, .share = 0.4 }));

				// The floor stops 2 m/s: the friction takes 0.8 of what goes along it, or all of it
				const double left = way * std::max(fast - 0.8, 0.0);

				CAPTURE(way);
				CAPTURE(fast);
				CheckVelocity(solver.Solve({ { way * fast, -2.0, 0.0 } }, kRounds), { left, 0.0, 0.0 });
			}
		}
	}

	TEST_CASE("a friction with a share below 0 holds nothing")
	{
		RowSolver solver = Begin();

		REQUIRE(solver.Add(Floor()));
		REQUIRE(solver.Add({ .way = { 1.0, 0.0, 0.0 }, .pressedBy = 0, .share = -0.4 }));
		CheckVelocity(solver.Solve({ { 2.0, -1.0, 0.0 }, {} }, kRounds), { 2.0, 0.0, 0.0 });
	}

	TEST_CASE("a soft row lets the body go slower than its goal by as much as it pushes")
	{
		auto solver = Begin();
		auto row = Floor();
		row.softness = 0.5;
		REQUIRE(solver.Add(row));

		// A push p leaves -2 + 0.5 p, which has to be -0.5 p: 2 Ns
		CheckVelocity(solver.Solve({ { 0.0, -2.0, 0.0 } }, kRounds), { 0.0, -1.0, 0.0 });
	}

	TEST_CASE("what a body keeps has none of what brought it out")
	{
		auto solver = Begin();
		auto row = Floor(1.5);
		row.softness = 0.5;
		REQUIRE(solver.Add(row));

		const auto solved = solver.Solve({ { 0.0, -2.0, 0.0 } }, kRounds);
		CHECK(solved.linear[1] > -0.5);

		CheckVelocity(solver.Keep(solved, kRounds), { 0.0, 0.0, 0.0 });

		// It takes back what it pushed, no more: a body that went up goes on
		solver.Begin(kBody);
		REQUIRE(solver.Add(Floor(1.5)));
		CheckVelocity(solver.Keep(solver.Solve({ { 0.0, 1.0, 0.0 } }, kRounds), kRounds), { 0.0, 1.0, 0.0 });
	}

	TEST_CASE("a row that the body does not yield to pushes nothing")
	{
		auto solver = Begin();
		REQUIRE(solver.Add({ .goal = 1.0, .keptGoal = 1.0 }));
		CheckVelocity(solver.Solve({ { 1.0, 0.0, 0.0 } }, kRounds), { 1.0, 0.0, 0.0 });
		CheckVelocity(solver.Keep({ { 1.0, 0.0, 0.0 } }, kRounds), { 1.0, 0.0, 0.0 });
	}

	TEST_CASE("a friction is pressed by a row before it, which is no friction")
	{
		auto solver = Begin();

		for (const int32_t pressedBy : { -2, 0, 1 })
		{
			CAPTURE(pressedBy);
			CHECK_FALSE(solver.Add({ .way = { 1.0, 0.0, 0.0 }, .pressedBy = pressedBy, .share = 1.0 }));
		}

		REQUIRE(solver.Add(Floor()));
		REQUIRE(solver.Add({ .way = { 1.0, 0.0, 0.0 }, .pressedBy = 0, .share = 1.0 }));
		CHECK_FALSE(solver.Add({ .way = { 0.0, 0.0, 1.0 }, .pressedBy = 1, .share = 1.0 }));

		// Those that are refused change nothing
		CheckVelocity(solver.Solve({ { 1.0, -2.0, 1.0 } }, kRounds), { 0.0, 0.0, 1.0 });
	}

	TEST_CASE("a script gives its rows one after the other, and reads both velocities in its lists")
	{
		LuaState state;

		REQUIRE(state.lua.safe_script(R"(
			tRows		= { 0, 1, 0, 0, 0, 0.5, 1.5, 0, 0.25, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0.4, "never read" }
			tBody		= { 0.5, 4, 0.5, 0.25, 4, 0.125, 4 }
			tVelocity	= { 3, -2, 0.5, 0, 0, 0 }
			tKept		= {}
			Solve(tRows, 2, tBody, tVelocity, 6, tKept, 3)
		)").valid());

		auto solver = Begin({ .yields = 0.5, .xx = 4.0, .xy = 0.5, .xz = 0.25, .yy = 4.0, .yz = 0.125, .zz = 4.0 });
		REQUIRE(solver.Add({ .way = { 0.0, 1.0, 0.0 }, .turn = { 0.0, 0.0, 0.5 }, .goal = 1.5, .softness = 0.25 }));
		REQUIRE(solver.Add({ .way = { 1.0, 0.0, 0.0 }, .pressedBy = 0, .share = 0.4 }));

		const auto solved = solver.Solve({ { 3.0, -2.0, 0.5 } }, 6);
		const auto kept = solver.Keep(solved, 3);

		for (int axis = 0; axis < 3; ++axis)
		{
			CAPTURE(axis);
			CHECK(state.lua["tVelocity"][axis + 1].get<double>() == solved.linear[axis]);
			CHECK(state.lua["tVelocity"][axis + 4].get<double>() == solved.angular[axis]);
			CHECK(state.lua["tKept"][axis + 1].get<double>() == kept.linear[axis]);
			CHECK(state.lua["tKept"][axis + 4].get<double>() == kept.angular[axis]);
		}
	}

	TEST_CASE("a script may leave out the velocity that is kept, and give no row")
	{
		LuaState state;

		CHECK(state.Call("{}, 0, { 1, 1, 0, 0, 1, 0, 1 }, { 1, 2, 3, 4, 5, 6 }, 8") == "");
		CHECK(state.Call("{}, -1, { 1, 1, 0, 0, 1, 0, 1 }, { 1, 2, 3, 4, 5, 6 }, 8, nil") == "");

		// Gone through no time, or less, the rows do nothing
		state.lua.script("tVelocity = { 0, -2, 0, 0, 0, 0 }");
		CHECK(state.Call("{ 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, 1, { 1, 1, 0, 0, 1, 0, 1 }, tVelocity, -1") == "");
		CHECK(state.lua["tVelocity"][2].get<double>() == -2.0);
	}

	TEST_CASE("a script is told what is wrong with its lists, and where")
	{
		LuaState state;

		const std::string body = "{ 1, 1, 0, 0, 1, 0, 1 }, ";
		const std::string velocity = "{ 0, 0, 0, 0, 0, 0 }, ";
		const std::string row = "0, 1, 0, 0, 0, 0, 0, 0, 0, ";

		for (const auto& [arguments, expected] : std::initializer_list<std::pair<std::string, std::string>>{
			{ "nil, 0, " + body + velocity + "1", "table expected" },
			{ "{}, 0, nil, " + velocity + "1", "table expected" },
			{ "{}, 0, " + body + "nil, 1", "table expected" },
			{ "{}, 'one', " + body + velocity + "1", "number expected" },
			{ "{}, 0, " + body + velocity + "1.5", "number has no integer representation" },
			{ "{}, 0, " + body + velocity + "1, {}", "number expected" },
			{ "{}, 0, " + body + velocity + "1, 4, 1", "table expected" },
			{ "{}, 0, { 1, 1, 0, 0, 1, 0 }, " + velocity + "1", "the body is a list of 7 numbers" },
			{ "{}, 0, " + body + "{ 0, 0, 0, 0, 0, {} }, 1", "the velocity is a list of 6 numbers" },
			{ "{ " + row + "0, 0, " + row + "0 }, 2, " + body + velocity + "1", "row 2 is not made of 11 numbers" },
			{ "{ " + row + "1, 1 }, 1, " + body + velocity + "1", "row 1 is pressed by one that is not before it" },
			{ "{ " + row + "-1, 1 }, 1, " + body + velocity + "1", "row 1 is pressed by one that is not before it" },
			{ "{ " + row + "0, 0, " + row + "0.5, 1 }, 2, " + body + velocity + "1", "row 2 is pressed by one that is not before it" },
			{ "{ " + row + "0 / 0, 1 }, 1, " + body + velocity + "1", "row 1 is pressed by one that is not before it" } })
		{
			CAPTURE(arguments);

			const std::string said = state.Call(arguments);
			CAPTURE(said);
			CHECK(said.find(expected) != std::string::npos);
		}

		// The line of the script, for what the lists hold
		CHECK(state.Call("{ 1 }, 1, " + body + velocity + "1").find(":1: Physics.SolveRows: row 1") != std::string::npos);
	}
}
