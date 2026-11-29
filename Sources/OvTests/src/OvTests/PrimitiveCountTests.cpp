/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <doctest/doctest.h>

#include <OvRendering/Utils/PrimitiveCount.h>

using baregl::types::EPrimitiveMode;
using OvRendering::Utils::GetPrimitiveCount;

TEST_SUITE("Frame info")
{
	TEST_CASE("a draw counts the primitives of its mode")
	{
		CHECK(GetPrimitiveCount(EPrimitiveMode::TRIANGLES, 36) == 12);
		CHECK(GetPrimitiveCount(EPrimitiveMode::TRIANGLE_STRIP, 6) == 4);
		CHECK(GetPrimitiveCount(EPrimitiveMode::TRIANGLE_FAN, 6) == 4);
		CHECK(GetPrimitiveCount(EPrimitiveMode::LINES, 10) == 5);
		CHECK(GetPrimitiveCount(EPrimitiveMode::LINE_STRIP, 10) == 9);
		CHECK(GetPrimitiveCount(EPrimitiveMode::LINE_LOOP, 10) == 10);
		CHECK(GetPrimitiveCount(EPrimitiveMode::POINTS, 7) == 7);
		CHECK(GetPrimitiveCount(EPrimitiveMode::LINES_ADJACENCY, 8) == 2);
		CHECK(GetPrimitiveCount(EPrimitiveMode::LINE_STRIP_ADJACENCY, 6) == 3);
		CHECK(GetPrimitiveCount(EPrimitiveMode::TRIANGLES_ADJACENCY, 12) == 2);
		CHECK(GetPrimitiveCount(EPrimitiveMode::TRIANGLE_STRIP_ADJACENCY, 10) == 3);
		CHECK(GetPrimitiveCount(EPrimitiveMode::PATCHES, 9) == 3);
	}

	TEST_CASE("too few elements make no primitive")
	{
		CHECK(GetPrimitiveCount(EPrimitiveMode::TRIANGLES, 2) == 0);
		CHECK(GetPrimitiveCount(EPrimitiveMode::TRIANGLE_STRIP, 2) == 0);
		CHECK(GetPrimitiveCount(EPrimitiveMode::LINE_STRIP, 1) == 0);
		CHECK(GetPrimitiveCount(EPrimitiveMode::LINE_LOOP, 1) == 0);
		CHECK(GetPrimitiveCount(EPrimitiveMode::TRIANGLE_STRIP_ADJACENCY, 5) == 0);
		CHECK(GetPrimitiveCount(EPrimitiveMode::POINTS, 0) == 0);
	}
}
