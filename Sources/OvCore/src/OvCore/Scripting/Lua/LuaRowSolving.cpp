/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

#include <sol/sol.hpp>

#include <OvCore/Scripting/Lua/LuaRowSolving.h>
#include <OvPhysics/Tools/RowSolver.h>

namespace
{
	using OvPhysics::Tools::RowBody;
	using OvPhysics::Tools::RowSolver;
	using OvPhysics::Tools::RowVelocity;
	using OvPhysics::Tools::VelocityRow;

	// The arguments of the function
	constexpr int kRows = 1;
	constexpr int kCount = 2;
	constexpr int kBody = 3;
	constexpr int kVelocity = 4;
	constexpr int kRounds = 5;
	constexpr int kKept = 6;
	constexpr int kKeptRounds = 7;

	/**
	* Reads numbers of a list, from a place on. Returns false if one of them is none
	*/
	template<size_t Count>
	bool Read(lua_State* p_luaState, int p_list, lua_Integer p_from, std::array<double, Count>& p_numbers)
	{
		for (size_t index = 0; index < Count; ++index)
		{
			int isNumber = 0;

			lua_rawgeti(p_luaState, p_list, p_from + static_cast<lua_Integer>(index));
			p_numbers[index] = lua_tonumberx(p_luaState, -1, &isNumber);
			lua_pop(p_luaState, 1);

			if (!isNumber)
			{
				return false;
			}
		}

		return true;
	}

	void Write(lua_State* p_luaState, int p_list, const RowVelocity& p_velocity)
	{
		for (int axis = 0; axis < 3; ++axis)
		{
			lua_pushnumber(p_luaState, p_velocity.linear[axis]);
			lua_rawseti(p_luaState, p_list, axis + 1);
			lua_pushnumber(p_luaState, p_velocity.angular[axis]);
			lua_rawseti(p_luaState, p_list, axis + 4);
		}
	}

	/**
	* Solves what the script gave, whose arguments are of the right types. Returns what is wrong with them, or nothing. It raises
	* no error of Lua itself: that would leave without freeing the rows
	*/
	std::string Solve(lua_State* p_luaState)
	{
		constexpr size_t kNumbers = 11;

		std::array<double, 7> body;
		std::array<double, 6> velocity;

		if (!Read(p_luaState, kBody, 1, body))
		{
			return "the body is a list of 7 numbers";
		}

		if (!Read(p_luaState, kVelocity, 1, velocity))
		{
			return "the velocity is a list of 6 numbers";
		}

		RowSolver solver;

		solver.Begin(RowBody{ body[0], body[1], body[2], body[3], body[4], body[5], body[6] });

		for (lua_Integer index = 0; index < lua_tointeger(p_luaState, kCount); ++index)
		{
			std::array<double, kNumbers> numbers;

			if (!Read(p_luaState, kRows, index * static_cast<lua_Integer>(kNumbers) + 1, numbers))
			{
				return "row " + std::to_string(index + 1) + " is not made of 11 numbers";
			}

			// It is the number of a row as a script counts them, 0 for none. One that is out of range is not for an integer to hold
			const double pressedBy = numbers[9];
			const bool known = pressedBy >= 0.0 && pressedBy <= static_cast<double>(index) && std::trunc(pressedBy) == pressedBy;

			const bool added = known && solver.Add(VelocityRow{
				.way = { numbers[0], numbers[1], numbers[2] },
				.turn = { numbers[3], numbers[4], numbers[5] },
				.goal = numbers[6],
				.keptGoal = numbers[7],
				.softness = numbers[8],
				.pressedBy = static_cast<int32_t>(pressedBy) - 1,
				.share = numbers[10]
			});

			if (!added)
			{
				return "row " + std::to_string(index + 1) + " is pressed by one that is not before it, or that is a friction";
			}
		}

		const auto rounds = [p_luaState](int p_argument)
		{
			return static_cast<uint32_t>(std::max<lua_Integer>(lua_tointeger(p_luaState, p_argument), 0));
		};

		const RowVelocity given{ { velocity[0], velocity[1], velocity[2] }, { velocity[3], velocity[4], velocity[5] } };
		const RowVelocity solved = solver.Solve(given, rounds(kRounds));

		Write(p_luaState, kVelocity, solved);

		if (lua_istable(p_luaState, kKept))
		{
			Write(p_luaState, kKept, solver.Keep(solved, rounds(kKeptRounds)));
		}

		return {};
	}
}

int OvCore::Scripting::SolveRows(lua_State* p_luaState)
{
	luaL_checktype(p_luaState, kRows, LUA_TTABLE);
	luaL_checkinteger(p_luaState, kCount);
	luaL_checktype(p_luaState, kBody, LUA_TTABLE);
	luaL_checktype(p_luaState, kVelocity, LUA_TTABLE);
	luaL_checkinteger(p_luaState, kRounds);

	if (!lua_isnoneornil(p_luaState, kKept))
	{
		luaL_checktype(p_luaState, kKept, LUA_TTABLE);
		luaL_checkinteger(p_luaState, kKeptRounds);
	}

	lua_settop(p_luaState, kKeptRounds);

	{
		const std::string wrong = Solve(p_luaState);

		if (wrong.empty())
		{
			return 0;
		}

		luaL_where(p_luaState, 1);
		lua_pushfstring(p_luaState, "Physics.SolveRows: %s", wrong.c_str());
		lua_concat(p_luaState, 2);
	}

	return lua_error(p_luaState);
}
