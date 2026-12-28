/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <cstdint>
#include <limits>
#include <string>

#include <doctest/doctest.h>
#include <sol/sol.hpp>

#include <OvCore/ResourceManagement/TextureManager.h>
#include <OvCore/Scripting/Lua/LuaApi.h>

using OvCore::ResourceManagement::TextureManager;

TEST_SUITE("Textures from Lua")
{
	TEST_CASE("a texture made from pixels is 1 to 4096 pixels on each side")
	{
		CHECK_FALSE(TextureManager::CheckPixelTextureSize(1, 1).has_value());
		CHECK_FALSE(TextureManager::CheckPixelTextureSize(4096, 384).has_value());
		CHECK(TextureManager::CheckPixelTextureSize(0, 4).has_value());
		CHECK(TextureManager::CheckPixelTextureSize(4, -1).has_value());
		CHECK(TextureManager::CheckPixelTextureSize(4, 4097).has_value());
		CHECK(TextureManager::CheckPixelTextureSize(4097, 4).value() == "a texture is 1 to 4096 pixels on each side, not 4097 by 4");
	}

	TEST_CASE("pixels are written to a region inside the texture, given exactly its pixels' bytes")
	{
		// The whole texture, a corner, one pixel, in RGBA and in Red
		CHECK_FALSE(TextureManager::CheckPixelRegion(64, 64, 4, 0, 0, 64, 64, 64 * 64 * 4).has_value());
		CHECK_FALSE(TextureManager::CheckPixelRegion(64, 32, 4, 60, 28, 4, 4, 64).has_value());
		CHECK_FALSE(TextureManager::CheckPixelRegion(4, 2, 1, 3, 1, 1, 1, 1).has_value());

		// Past each edge, before the first column, at no pixel
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, 60, 0, 5, 1, 20).has_value());
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, 0, 63, 1, 2, 8).has_value());
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, -1, 0, 1, 1, 4).has_value());
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, 0, -1, 1, 1, 4).has_value());
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, 64, 0, 1, 1, 4).has_value());
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, 0, 0, 0, 4, 0).has_value());
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, 0, 0, 4, -1, 0).value() == "the region of 4 by -1 pixels is empty");
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, 60, 0, 5, 1, 20).value() == "the region of 5 by 1 pixels at (60, 0) goes out of the texture of 64 by 64");

		// A size whose sum with the corner would wrap around
		CHECK(TextureManager::CheckPixelRegion(64, 64, 4, 1, 0, std::numeric_limits<int64_t>::max(), 1, 4).has_value());

		// Bytes of another count: RGBA bytes for a Red texture, and the reverse
		CHECK(TextureManager::CheckPixelRegion(4, 2, 1, 0, 0, 4, 2, 32).value() == "4 by 2 pixels of 1 byte are 8 bytes, not 32");
		CHECK(TextureManager::CheckPixelRegion(4, 2, 4, 0, 0, 4, 2, 8).value() == "4 by 2 pixels of 4 bytes are 32 bytes, not 8");
	}

	TEST_CASE("Resources.CreateTexture refuses what it cannot make, and says why, before making anything")
	{
		sol::state state;
		OvCore::Scripting::LuaApi::OpenLibraries(state);
		OvCore::Scripting::LuaApi::Bind(state);

		state.script(R"(
			local cases = {
				{ "", 4, 4 },
				{ 12, 4, 4 },
				{ "Map", 0, 4 },
				{ "Map", 4, 5000 },
				{ "Map", 2.5, 4 },
				{ "Map", "4", 4 },
				{ "Map", 4, 4, "Nearest" },
				{ "Map", 4, 4, { "Nearest" } },
				{ "Map", 4, 4, { Colour = "Red" } },
				{ "Map", 4, 4, { Filter = "Smooth" } },
				{ "Map", 4, 4, { Wrap = 1 } },
				{ "Map", 4, 4, { Format = "RG" } },
				{ "Map", 4, 4, { Mipmaps = "yes" } }
			}

			reasons = {}

			for index, case in ipairs(cases) do
				local texture, why = Resources.CreateTexture(case[1], case[2], case[3], case[4])
				reasons[index] = texture == nil and type(why) == "string" and why or "made"
			end
		)");

		const sol::table reasons = state["reasons"];
		CHECK(reasons.get<std::string>(1) == "the path must be a non-empty string");
		CHECK(reasons.get<std::string>(2) == "the path must be a non-empty string");
		CHECK(reasons.get<std::string>(3) == "a texture is 1 to 4096 pixels on each side, not 0 by 4");
		CHECK(reasons.get<std::string>(4) == "a texture is 1 to 4096 pixels on each side, not 4 by 5000");
		CHECK(reasons.get<std::string>(5) == "the width and the height must be whole numbers");
		CHECK(reasons.get<std::string>(6) == "the width and the height must be whole numbers");
		CHECK(reasons.get<std::string>(7) == "the options must be a table");
		CHECK(reasons.get<std::string>(8) == "the options are named fields (Filter, Wrap, Mipmaps, Format)");
		CHECK(reasons.get<std::string>(9) == "the options have no field 'Colour' (Filter, Wrap, Mipmaps, Format)");
		CHECK(reasons.get<std::string>(10) == "Filter must be \"Linear\" or \"Nearest\"");
		CHECK(reasons.get<std::string>(11) == "Wrap must be \"Clamp\" or \"Repeat\"");
		CHECK(reasons.get<std::string>(12) == "Format must be \"RGBA\", \"Red\" or \"HDR\"");
		CHECK(reasons.get<std::string>(13) == "Mipmaps must be a boolean");
	}

	TEST_CASE("Texture() still makes an asset reference")
	{
		sol::state state;
		OvCore::Scripting::LuaApi::OpenLibraries(state);
		OvCore::Scripting::LuaApi::Bind(state);

		state.script(R"(
			local reference = Texture()
			isReference = type(reference) == "userdata" and reference.path == ""
		)");

		CHECK(state.get<bool>("isReference"));
	}
}
