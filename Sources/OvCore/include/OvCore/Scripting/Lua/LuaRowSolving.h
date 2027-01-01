/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

struct lua_State;

namespace OvCore::Scripting
{
	/**
	* Physics.SolveRows(rows, count, body, velocity, rounds, kept, keptRounds), for a script that moves a body itself: see
	* OvPhysics::Tools::RowSolver. The lists are made of plain numbers, which are read and written in place: a script solves
	* tens of rows a frame without making a value
	* @param p_luaState
	*/
	int SolveRows(lua_State* p_luaState);
}
