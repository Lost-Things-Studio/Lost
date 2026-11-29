/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <array>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include <OvCore/Helpers/DistanceField.h>
#include <OvCore/Scripting/Lua/LuaApi.h>
#include <sol/sol.hpp>
#include <OvTests/TestUtils.h>

using OvDebug::ELogLevel;

TEST_SUITE("Distance field")
{
	TEST_CASE("a shape that is not finite or too large is left out, with a warning")
	{
		OvTests::LogCapture logs;
		OvCore::Helpers::DistanceField field;
		const float nan = std::numeric_limits<float>::quiet_NaN();

		field.AddBox({ 0.0f, 0.0f, 0.0f }, { nan, 1.0f, 1.0f });
		field.AddTube({ 0.0f, 0.0f, 0.0f }, { 4.0f, 0.0f, 0.0f }, nan, 1.0f, 1.0f, 1.0f);
		field.AddPillar({ 0.0f, 0.0f, 0.0f }, std::numeric_limits<float>::infinity(), 1.0f);
		field.AddEllipsoid({ 0.0f, 0.0f, 0.0f }, { 1.0e7f, 1.0e7f, 1.0e7f }, 1.0f);
		field.AddLight({ nan, 0.0f, 0.0f }, 2.0f);
		CHECK(logs.Count(ELogLevel::LOG_WARNING) == 5);

		field.AddBox({ 0.0f, 0.0f, 0.0f }, { 4.0f, 2.0f, 4.0f });
		field.AddLight({ 1.0f, 1.0f, 1.0f }, 2.0f);
		CHECK(logs.Count(ELogLevel::LOG_WARNING) == 5);
	}

	TEST_CASE("blocks meshed on worker threads are the blocks meshed one by one, in their order")
	{
		OvCore::Helpers::DistanceField field;
		field.SetSeed(7);
		field.SetNoise(0.3f, 0.5f, 3);
		field.AddTube({ -8.0f, 0.0f, 0.0f }, { 8.0f, 0.0f, 0.0f }, 3.0f, 2.0f, -2.0f, 1.0f);
		field.AddEllipsoid({ 0.0f, 0.0f, 6.0f }, { 4.0f, 3.0f, 4.0f }, -2.0f);

		// Blocks of 16 voxels of 0.5 m, some crossed by the surface and some far from it
		std::vector<std::array<int32_t, 3>> blocks;
		for (int32_t x = -48; x <= 32; x += 16)
			for (int32_t y = -16; y <= 0; y += 16)
				for (int32_t z = -16; z <= 16; z += 16)
					blocks.push_back({ x, y, z });

		const auto meshes = field.MeshBlocks(blocks, 16, 0.5f);
		REQUIRE(meshes.size() == blocks.size());

		size_t crossed = 0;
		for (size_t index = 0; index < blocks.size(); ++index)
		{
			CAPTURE(index);
			const auto alone = field.Mesh(blocks[index][0], blocks[index][1], blocks[index][2], 16, 0.5f);
			REQUIRE(alone.has_value() == meshes[index].has_value());

			if (alone)
			{
				++crossed;
				REQUIRE(alone->vertices.size() == meshes[index]->vertices.size());
				CHECK(alone->indices == meshes[index]->indices);
				CHECK(std::memcmp(alone->vertices.data(), meshes[index]->vertices.data(), alone->vertices.size() * sizeof(alone->vertices[0])) == 0);
			}
		}

		CHECK(crossed > 0);
		CHECK(crossed < blocks.size());
		CHECK(field.MeshBlocks({}, 16, 0.5f).empty());
	}

	TEST_CASE("from Lua, a list of blocks gives a mesh or false each, and a block that is not { x, y, z } is refused")
	{
		sol::state lua;
		OvCore::Scripting::LuaApi::OpenLibraries(lua);
		OvCore::Scripting::LuaApi::Bind(lua);

		const auto run = [&](const std::string& p_chunk)
		{
			const auto result = lua.safe_script(p_chunk, sol::script_pass_on_error);
			REQUIRE(result.valid());
			const sol::object value = result;
			return value.as<std::string>();
		};

		const std::string setup =
			"local field = DistanceField.new() "
			"field:AddEllipsoid(Vector3.new(0, 0, 0), Vector3.new(3, 3, 3), -10) ";

		CHECK(run(setup +
			"local meshes, why = field:MeshBlocks({ { x = -8, y = -8, z = -8 }, { x = 64, y = 64, z = 64 } }, 16, 0.5) "
			"return tostring(#meshes) .. ' ' .. tostring(meshes[1] ~= false) .. ' ' .. tostring(meshes[2]) .. ' ' .. tostring(why)")
			== "2 true false nil");

		CHECK(run(setup +
			"local meshes, why = field:MeshBlocks({ { x = 0.5, y = 0, z = 0 } }, 16, 0.5) "
			"return tostring(meshes) .. ': ' .. why") == "nil: the block 1 has no whole number x");

		CHECK(run(setup +
			"local meshes, why = field:MeshBlocks({ 4 }, 16, 0.5) return tostring(meshes) .. ': ' .. why")
			== "nil: the block 1 is not a table");

		CHECK(run(setup +
			"local meshes, why = field:MeshBlocks(4, 16, 0.5) return tostring(meshes) .. ': ' .. why")
			== "nil: the blocks must be an array of { x, y, z }");
	}
}
