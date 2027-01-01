/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <bit>
#include <cstdint>
#include <initializer_list>
#include <random>
#include <string>

#include <doctest/doctest.h>
#include <OvCore/Scripting/Lua/LuaComponentRef.h>

#include <OvCore/Scripting/Lua/LuaApi.h>
#include <OvMaths/FQuaternion.h>
#include <OvMaths/FVector3.h>

namespace
{
	using OvMaths::FQuaternion;
	using OvMaths::FVector3;

	constexpr int kTries = 200;

	bool AreSame(float p_left, float p_right)
	{
		return std::bit_cast<uint32_t>(p_left) == std::bit_cast<uint32_t>(p_right);
	}

	bool AreSame(const FVector3& p_left, const FVector3& p_right)
	{
		return AreSame(p_left.x, p_right.x) && AreSame(p_left.y, p_right.y) && AreSame(p_left.z, p_right.z);
	}

	bool AreSame(const FQuaternion& p_left, const FQuaternion& p_right)
	{
		return AreSame(p_left.x, p_right.x) && AreSame(p_left.y, p_right.y) && AreSame(p_left.z, p_right.z) &&
			AreSame(p_left.w, p_right.w);
	}

	/**
	* A Lua state with the engine's bindings, and two vectors, two rotations and a number that change at each try
	*/
	struct CallFixture
	{
		sol::state lua;
		std::mt19937 random{ 7 };
		FVector3 v, w;
		FQuaternion q, r;
		float n = 0.0f;

		CallFixture()
		{
			OvCore::Scripting::LuaApi::OpenLibraries(lua);
			OvCore::Scripting::LuaApi::Bind(lua);
		}

		float Draw()
		{
			return std::uniform_real_distribution<float>(-10.0f, 10.0f)(random);
		}

		void DrawAll()
		{
			v = { Draw(), Draw(), Draw() };
			w = { Draw(), Draw(), Draw() };
			q = FQuaternion::Normalize({ Draw(), Draw(), Draw(), Draw() });
			r = FQuaternion::Normalize({ Draw(), Draw(), Draw(), Draw() });
			n = Draw() / 20.0f + 0.5f;
			lua["v"] = v;
			lua["w"] = w;
			lua["q"] = q;
			lua["r"] = r;
			lua["n"] = n;
		}

		/**
		* Checks that an expression of v, w, q, r and n gives to the bit what the maths library does
		*/
		template<typename Function>
		void Gives(const std::string& p_expression, Function p_function)
		{
			CAPTURE(p_expression);
			const sol::protected_function call = lua.load("return " + p_expression);

			for (int i = 0; i < kTries; ++i)
			{
				DrawAll();
				const auto expected = p_function();
				const auto result = call();
				REQUIRE(result.valid());
				CHECK(AreSame(result.template get<std::remove_cv_t<decltype(expected)>>(), expected));
			}
		}

		/**
		* Returns true if what an expression gives was made without going through sol, whose userdata have a user value
		*/
		bool IsMadeDirectly(const std::string& p_expression)
		{
			DrawAll();
			const sol::protected_function_result result = lua.safe_script("return " + p_expression);
			REQUIRE(result.valid());
			const int type = lua_getiuservalue(lua.lua_state(), -1, 1);
			lua_pop(lua.lua_state(), 1);
			return type == LUA_TNONE;
		}

		bool IsTrue(const std::string& p_chunk)
		{
			return lua.safe_script(p_chunk).get<bool>();
		}
	};
}

TEST_SUITE("Maths calls")
{
	TEST_CASE_FIXTURE(CallFixture, "the calls of a vector give what the maths library does, to the bit")
	{
		Gives("Vector3.new(n, 2, 0.1)", [&] { return FVector3(n, 2.0f, 0.1f); });
		Gives("v + w", [&] { return v + w; });
		Gives("v - w", [&] { return v - w; });
		Gives("-v", [&] { return -v; });
		Gives("v * n", [&] { return v * n; });
		Gives("v * 3", [&] { return v * 3.0f; });
		Gives("v * w", [&] { return v * w; });
		Gives("v / n", [&] { return v / n; });
		Gives("v.x", [&] { return v.x; });
		Gives("v.y", [&] { return v.y; });
		Gives("v.z", [&] { return v.z; });
		Gives("v:Length()", [&] { return FVector3::Length(v); });
		Gives("v:Normalize()", [&] { return FVector3::Normalize(v); });
		Gives("v:Dot(w)", [&] { return FVector3::Dot(v, w); });
		Gives("v:Cross(w)", [&] { return FVector3::Cross(v, w); });
		Gives("Vector3.Distance(v, w)", [&] { return FVector3::Distance(v, w); });
		Gives("Vector3.Lerp(v, w, n)", [&] { return FVector3::Lerp(v, w, n); });
	}

	TEST_CASE_FIXTURE(CallFixture, "the calls of a rotation give what the maths library does, to the bit")
	{
		Gives("Quaternion.new(n, 0, 1, 0.5)", [&] { return FQuaternion(n, 0.0f, 1.0f, 0.5f); });
		Gives("Quaternion.new(v)", [&] { return FQuaternion(v); });
		Gives("q * r", [&] { return q * r; });
		Gives("q * v", [&] { return q * v; });
		Gives("q.x", [&] { return q.x; });
		Gives("q.y", [&] { return q.y; });
		Gives("q.z", [&] { return q.z; });
		Gives("q.w", [&] { return q.w; });
		Gives("q:Normalize()", [&] { return FQuaternion::Normalize(q); });
		Gives("q:Inverse()", [&] { return FQuaternion::Inverse(q); });
		Gives("Quaternion.Slerp(q, r, n)", [&] { return FQuaternion::Slerp(q, r, n); });
		Gives("Quaternion.RotatePoint(v, q)", [&] { return FQuaternion::RotatePoint(v, q); });
	}

	TEST_CASE_FIXTURE(CallFixture, "the calls make their values themselves")
	{
		for (const char* expression : { "Vector3.new(1, 2, 3)", "v + w", "v - w", "-v", "v * n", "v * w", "v / n", "v:Normalize()",
			"v:Cross(w)", "Vector3.Lerp(v, w, n)", "Quaternion.new(0, 0, 0, 1)", "Quaternion.new(v)", "q * r", "q * v",
			"q:Normalize()", "q:Inverse()", "Quaternion.Slerp(q, r, n)", "Quaternion.RotatePoint(v, q)" })
		{
			CAPTURE(expression);
			CHECK(IsMadeDirectly(expression));
		}
	}

	TEST_CASE_FIXTURE(CallFixture, "a value that C++ holds takes the same calls, and is read as it is by then")
	{
		DrawAll();
		FVector3 held{ 3.0f, 4.0f, 0.0f };
		const FQuaternion turn{ 0.0f, 0.0f, 0.0f, 1.0f };
		lua["held"] = &held;
		lua["turn"] = &turn;

		CHECK(IsTrue("return held:Length() == 5 and held.x == 3"));
		CHECK(IsTrue("return (held + Vector3.new(1, 0, 0)).x == 4 and (Vector3.new(1, 0, 0) - held).x == -2"));
		CHECK(IsTrue("return (held * 2).y == 8 and (-held).y == -4 and (turn * held).y == 4"));
		CHECK(IsTrue("return Vector3.Distance(held, Vector3.new(3, 4, 1)) == 1 and Quaternion.RotatePoint(held, turn).x == 3"));

		held.x = 0.0f;
		CHECK(IsTrue("return held:Length() == 4"));
	}

	TEST_CASE_FIXTURE(CallFixture, "a field that a script writes is the one that the calls read")
	{
		DrawAll();
		CHECK(IsTrue("local a = Vector3.new(1, 2, 3); a.x = 5; return a.x == 5 and (a + a).x == 10 and a:Length() > 6"));
		CHECK(IsTrue("local a = Quaternion.new(0, 0, 0, 1); a.w = 0.5; return a.w == 0.5"));
	}

	TEST_CASE_FIXTURE(CallFixture, "what the calls leave aside is done as before")
	{
		DrawAll();
		CHECK(IsTrue("return Vector3.new().x == 0 and Vector3.Up().y == 1 and v.nothing == nil and q.nothing == nil"));
		CHECK(IsTrue("return Quaternion.new().w == 1 and (q * 2).x == q.x * 2 and v:AngleBetween(v) ~= nil"));
		CHECK(IsTrue("return Quaternion.RotatePoint(Vector3.new(2, 0, 0), Quaternion.new(), Vector3.new(1, 0, 0)).x == 1"));
		CHECK(IsTrue("return tostring(Vector3.new(1, 2, 3)):sub(1, 2) == '(1'"));
		CHECK_FALSE(lua.safe_script("return Vector3.new(1, 2)", sol::script_pass_on_error).valid());
		CHECK_FALSE(lua.safe_script("return 2 * v", sol::script_pass_on_error).valid());
		CHECK_FALSE(lua.safe_script("return v.x.y", sol::script_pass_on_error).valid());
		CHECK_FALSE(lua.safe_script("return v + q", sol::script_pass_on_error).valid());
	}

	TEST_CASE_FIXTURE(CallFixture, "a function that a script gives to the type is the one that its values have")
	{
		DrawAll();
		CHECK(IsTrue("function Vector3.Half(p_v) return p_v * 0.5 end; return Vector3.new(4, 0, 0):Half().x == 2"));
		CHECK(IsTrue("function Vector3.Length() return 7 end; return Vector3.new(4, 0, 0):Length() == 7"));
	}
}
