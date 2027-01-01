/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <functional>
#include <new>
#include <tuple>
#include <type_traits>
#include <utility>

#include <OvCore/Scripting/Lua/LuaComponentRef.h>
#include <OvCore/Scripting/Lua/LuaMathCalls.h>

namespace
{
	using OvMaths::FQuaternion;
	using OvMaths::FVector3;

	// The upvalues of a call. Those of the function that sol made come first, where that function looks for them: it is
	// called in the frame of the call, so that its errors name what the script wrote
	constexpr int kSolUpvalues = 5;
	constexpr int kVector3 = lua_upvalueindex(kSolUpvalues + 1);
	constexpr int kQuaternion = lua_upvalueindex(kSolUpvalues + 2);
	constexpr int kSolFunction = lua_upvalueindex(kSolUpvalues + 3);
	constexpr int kFunctions = lua_upvalueindex(kSolUpvalues + 4);
	constexpr int kUpvalues = kSolUpvalues + 4;

	template<typename T>
	constexpr int MetatableOf = std::is_same_v<T, FVector3> ? kVector3 : kQuaternion;

	/**
	* A maths value in its userdata, as sol lays it out: the address that it is read through, then the value
	*/
	template<typename T>
	struct Boxed
	{
		T* address;
		T value;
	};

	/**
	* An argument of a call: a maths value held by value, or a number
	*/
	template<typename T>
	struct Argument
	{
		const T* value = nullptr;

		bool Take(lua_State* p_luaState, int p_index)
		{
			void* memory = lua_touserdata(p_luaState, p_index);

			if (!memory || !lua_getmetatable(p_luaState, p_index))
			{
				return false;
			}

			const bool same = lua_rawequal(p_luaState, -1, MetatableOf<T>);
			lua_pop(p_luaState, 1);

			if (same)
			{
				value = static_cast<Boxed<T>*>(memory)->address;
			}

			return same;
		}

		const T& Get() const
		{
			return *value;
		}
	};

	template<>
	struct Argument<float>
	{
		float value = 0.0f;

		bool Take(lua_State* p_luaState, int p_index)
		{
			if (lua_type(p_luaState, p_index) != LUA_TNUMBER)
			{
				return false;
			}

			value = static_cast<float>(lua_tonumber(p_luaState, p_index));
			return true;
		}

		float Get() const
		{
			return value;
		}
	};

	void Push(lua_State* p_luaState, float p_value)
	{
		lua_pushnumber(p_luaState, static_cast<lua_Number>(p_value));
	}

	template<typename T>
	void Push(lua_State* p_luaState, const T& p_value)
	{
		auto* boxed = static_cast<Boxed<T>*>(lua_newuserdatauv(p_luaState, sizeof(Boxed<T>), 0));
		boxed->address = new (&boxed->value) T(p_value);
		lua_pushvalue(p_luaState, MetatableOf<T>);
		lua_setmetatable(p_luaState, -2);
	}

	/**
	* A function of the maths library, and the arguments it takes
	*/
	template<auto Function, typename... Arguments>
	struct Overload
	{
		/**
		* Calls it if the script gave just what it takes, and returns whether it did
		*/
		static bool Try(lua_State* p_luaState)
		{
			return lua_gettop(p_luaState) == sizeof...(Arguments) && TryWith(p_luaState, std::index_sequence_for<Arguments...>{});
		}

	private:
		template<size_t... Indices>
		static bool TryWith(lua_State* p_luaState, std::index_sequence<Indices...>)
		{
			std::tuple<Argument<Arguments>...> arguments;

			if (!(std::get<Indices>(arguments).Take(p_luaState, static_cast<int>(Indices) + 1) && ...))
			{
				return false;
			}

			Push(p_luaState, std::invoke(Function, std::get<Indices>(arguments).Get()...));
			return true;
		}
	};

	/**
	* What sol made of the same function takes the call
	*/
	int CallSol(lua_State* p_luaState)
	{
		return lua_tocfunction(p_luaState, kSolFunction)(p_luaState);
	}

	/**
	* A call from a script: the first of the overloads that takes what it gave, or sol's function
	*/
	template<typename... Overloads>
	int Call(lua_State* p_luaState)
	{
		return (Overloads::Try(p_luaState) || ...) ? 1 : CallSol(p_luaState);
	}

	/**
	* A negation: Lua gives its operand twice, and one is enough
	*/
	int Negate(lua_State* p_luaState)
	{
		Argument<FVector3> vector;

		if (!vector.Take(p_luaState, 1))
		{
			return CallSol(p_luaState);
		}

		Push(p_luaState, -vector.Get());
		return 1;
	}

	/**
	* Returns the field of a value that is named by one letter, or nullptr
	*/
	const float* GetField(const FVector3& p_value, char p_name)
	{
		switch (p_name)
		{
		case 'x': return &p_value.x;
		case 'y': return &p_value.y;
		case 'z': return &p_value.z;
		default: return nullptr;
		}
	}

	const float* GetField(const FQuaternion& p_value, char p_name)
	{
		switch (p_name)
		{
		case 'x': return &p_value.x;
		case 'y': return &p_value.y;
		case 'z': return &p_value.z;
		case 'w': return &p_value.w;
		default: return nullptr;
		}
	}

	/**
	* What a script reads on a value: one of its fields, or a function from the table of its type
	*/
	template<typename T>
	int Index(lua_State* p_luaState)
	{
		if (lua_type(p_luaState, 1) != LUA_TUSERDATA || lua_type(p_luaState, 2) != LUA_TSTRING)
		{
			return CallSol(p_luaState);
		}

		size_t length = 0;
		const char* name = lua_tolstring(p_luaState, 2, &length);

		if (length == 1)
		{
			if (const float* field = GetField(*static_cast<Boxed<T>*>(lua_touserdata(p_luaState, 1))->address, *name))
			{
				Push(p_luaState, *field);
				return 1;
			}
		}

		lua_pushvalue(p_luaState, 2);

		if (lua_rawget(p_luaState, kFunctions) != LUA_TNIL)
		{
			return 1;
		}

		lua_settop(p_luaState, 2);
		return CallSol(p_luaState);
	}

	/**
	* A type whose calls are hastened: the metatable of its values, and the table that scripts know it by
	*/
	class Type
	{
	public:
		template<typename T>
		static Type Of(lua_State* p_luaState)
		{
			lua_getglobal(p_luaState, OvCore::Scripting::LuaMathName<T>);
			luaL_getmetatable(p_luaState, sol::usertype_traits<T>::metatable().c_str());
			return Type(p_luaState);
		}

		/**
		* Puts a call in the place of a function of the type
		*/
		void SetFunction(const char* p_name, lua_CFunction p_call) const
		{
			Set(m_functions, p_name, p_call);
		}

		/**
		* Puts a call in the place of what the values do for an operator, or for a field
		*/
		void SetOperator(const char* p_name, lua_CFunction p_call) const
		{
			Set(m_metatable, p_name, p_call);
		}

	private:
		explicit Type(lua_State* p_luaState) :
			m_luaState(p_luaState),
			m_functions(lua_gettop(p_luaState) - 1),
			m_metatable(lua_gettop(p_luaState))
		{
		}

		void Set(int p_table, const char* p_name, lua_CFunction p_call) const
		{
			lua_getfield(m_luaState, p_table, p_name);
			const int function = lua_gettop(m_luaState);
			int upvalues = 0;

			while (lua_getupvalue(m_luaState, function, upvalues + 1))
			{
				++upvalues;
			}

			if (!lua_iscfunction(m_luaState, function) || upvalues > kSolUpvalues)
			{
				lua_settop(m_luaState, function - 1);
				return;
			}

			lua_settop(m_luaState, function + kSolUpvalues);
			luaL_getmetatable(m_luaState, sol::usertype_traits<FVector3>::metatable().c_str());
			luaL_getmetatable(m_luaState, sol::usertype_traits<FQuaternion>::metatable().c_str());
			lua_pushcfunction(m_luaState, lua_tocfunction(m_luaState, function));
			lua_pushvalue(m_luaState, m_functions);
			lua_pushcclosure(m_luaState, p_call, kUpvalues);
			lua_pushstring(m_luaState, p_name);
			lua_insert(m_luaState, -2);
			lua_rawset(m_luaState, p_table);
			lua_settop(m_luaState, function - 1);
		}

		lua_State* m_luaState;
		int m_functions;
		int m_metatable;
	};

	void HastenVector3(lua_State* p_luaState)
	{
		using Pair = FVector3(FVector3::*)(const FVector3&) const;
		using Scale = FVector3(FVector3::*)(float) const;

		constexpr auto create = [](float p_x, float p_y, float p_z) { return FVector3(p_x, p_y, p_z); };

		const Type type = Type::Of<FVector3>(p_luaState);

		type.SetFunction("new", &Call<Overload<create, float, float, float>>);
		type.SetFunction("Length", &Call<Overload<&FVector3::Length, FVector3>>);
		type.SetFunction("Normalize", &Call<Overload<&FVector3::Normalize, FVector3>>);
		type.SetFunction("Dot", &Call<Overload<&FVector3::Dot, FVector3, FVector3>>);
		type.SetFunction("Cross", &Call<Overload<&FVector3::Cross, FVector3, FVector3>>);
		type.SetFunction("Distance", &Call<Overload<&FVector3::Distance, FVector3, FVector3>>);
		type.SetFunction("Lerp", &Call<Overload<&FVector3::Lerp, FVector3, FVector3, float>>);

		type.SetOperator("__index", &Index<FVector3>);
		type.SetOperator("__unm", &Negate);
		type.SetOperator("__add", &Call<Overload<static_cast<Pair>(&FVector3::operator+), FVector3, FVector3>>);
		type.SetOperator("__sub", &Call<Overload<static_cast<Pair>(&FVector3::operator-), FVector3, FVector3>>);
		type.SetOperator("__mul", &Call<
			Overload<static_cast<Scale>(&FVector3::operator*), FVector3, float>,
			Overload<static_cast<Pair>(&FVector3::operator*), FVector3, FVector3>>);
		type.SetOperator("__div", &Call<Overload<static_cast<Scale>(&FVector3::operator/), FVector3, float>>);
	}

	void HastenQuaternion(lua_State* p_luaState)
	{
		using Turn = FVector3(FQuaternion::*)(const FVector3&) const;
		using Pair = FQuaternion(FQuaternion::*)(const FQuaternion&) const;
		using RotatePoint = FVector3(*)(const FVector3&, const FQuaternion&);

		constexpr auto create = [](float p_x, float p_y, float p_z, float p_w) { return FQuaternion(p_x, p_y, p_z, p_w); };
		constexpr auto createFromAngles = [](const FVector3& p_angles) { return FQuaternion(p_angles); };

		const Type type = Type::Of<FQuaternion>(p_luaState);

		type.SetFunction("new", &Call<
			Overload<create, float, float, float, float>,
			Overload<createFromAngles, FVector3>>);
		type.SetFunction("Normalize", &Call<Overload<&FQuaternion::Normalize, FQuaternion>>);
		type.SetFunction("Inverse", &Call<Overload<&FQuaternion::Inverse, FQuaternion>>);
		type.SetFunction("Slerp", &Call<Overload<&FQuaternion::Slerp, FQuaternion, FQuaternion, float>>);
		type.SetFunction("RotatePoint", &Call<
			Overload<static_cast<RotatePoint>(&FQuaternion::RotatePoint), FVector3, FQuaternion>>);

		type.SetOperator("__index", &Index<FQuaternion>);
		type.SetOperator("__mul", &Call<
			Overload<static_cast<Pair>(&FQuaternion::operator*), FQuaternion, FQuaternion>,
			Overload<static_cast<Turn>(&FQuaternion::operator*), FQuaternion, FVector3>>);
	}
}

void OvCore::Scripting::HastenMathCalls(lua_State* p_luaState)
{
	const int top = lua_gettop(p_luaState);

	HastenVector3(p_luaState);
	HastenQuaternion(p_luaState);

	lua_settop(p_luaState, top);
}
