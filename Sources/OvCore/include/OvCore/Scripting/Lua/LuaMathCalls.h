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
	* Has the maths calls that scripts make by the thousand a frame go straight to the maths library: what Vector3 and
	* Quaternion are made by, their fields, their operators and their most frequent functions. Any other use of them, a
	* wrong argument included, goes through the function that sol made, as before. To call once the maths usertypes are bound
	* and their metatables marked
	* @param p_luaState
	*/
	void HastenMathCalls(lua_State* p_luaState);
}
