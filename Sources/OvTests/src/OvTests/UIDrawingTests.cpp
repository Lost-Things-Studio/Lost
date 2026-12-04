/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <cmath>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

#include <doctest/doctest.h>
#include <sol/sol.hpp>
#include <tinyxml2.h>

#include <OvCore/ECS/Actor.h>
#include <OvCore/ECS/Components/UI/CDrawing.h>
#include <OvCore/SceneSystem/Scene.h>
#include <OvCore/SceneSystem/SceneHistory.h>
#include <OvCore/SceneSystem/SceneManager.h>
#include <OvCore/Scripting/Lua/LuaApi.h>

using OvCore::ECS::Components::UI::CDrawing;
using OvMaths::FVector2;
using OvMaths::FVector4;

namespace
{
	const FVector4 kRed{ 1.0f, 0.0f, 0.0f, 1.0f };
	const FVector4 kBlue{ 0.0f, 0.0f, 1.0f, 0.5f };

	/**
	* The area the triangles cover, each counted once whichever way it turns
	*/
	float Area(const CDrawing& p_drawing)
	{
		const auto& corners = p_drawing.GetTriangles();
		float area = 0.0f;

		for (size_t index = 0; index + 2 < corners.size(); index += 3)
		{
			const FVector2 a = corners[index].position;
			const FVector2 b = corners[index + 1].position;
			const FVector2 c = corners[index + 2].position;
			area += std::abs((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) * 0.5f;
		}

		return area;
	}

	size_t TriangleCount(const CDrawing& p_drawing)
	{
		return p_drawing.GetTriangles().size() / 3;
	}

	/**
	* The smallest rectangle the shapes fit in: its left, top, right and bottom
	*/
	FVector4 Bounds(const CDrawing& p_drawing)
	{
		FVector4 bounds{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest() };

		for (const auto& corner : p_drawing.GetTriangles())
		{
			bounds.x = std::min(bounds.x, corner.position.x);
			bounds.y = std::min(bounds.y, corner.position.y);
			bounds.z = std::max(bounds.z, corner.position.x);
			bounds.w = std::max(bounds.w, corner.position.y);
		}

		return bounds;
	}

	struct Drawn
	{
		OvCore::SceneSystem::Scene scene{ "", "" };
		CDrawing& drawing = scene.CreateActor("Panel").AddComponent<CDrawing>();
	};
}

TEST_SUITE("UI drawing")
{
	TEST_CASE("rectangles and gradients: two triangles, their corners' colours, a negative size from the other side")
	{
		Drawn drawn;
		auto& drawing = drawn.drawing;
		CHECK(drawing.GetName() == "Drawing");
		CHECK(drawing.GetShapeCount() == 0);

		drawing.DrawRect({ 10.0f, 20.0f }, { 30.0f, 40.0f }, kRed);
		CHECK(drawing.GetShapeCount() == 1);
		CHECK(TriangleCount(drawing) == 2);
		CHECK(Area(drawing) == doctest::Approx(1200.0f));
		CHECK(Bounds(drawing).x == 10.0f);
		CHECK(Bounds(drawing).w == 60.0f);
		CHECK(drawing.GetTriangles()[0].color.x == 1.0f);

		// Drawn from its bottom-right corner, the same rectangle
		drawing.Clear();
		drawing.DrawRect({ 40.0f, 60.0f }, { -30.0f, -40.0f }, kRed);
		CHECK(Bounds(drawing).x == 10.0f);
		CHECK(Bounds(drawing).y == 20.0f);
		CHECK(Area(drawing) == doctest::Approx(1200.0f));

		// Too small to be seen, or not a number: not a shape
		drawing.Clear();
		drawing.DrawRect({ 0.0f, 0.0f }, { 0.0f, 10.0f }, kRed);
		drawing.DrawRect({ 0.0f, 0.0f }, { NAN, 10.0f }, kRed);
		drawing.DrawRect({ 0.0f, 0.0f }, { 10.0f, 10.0f }, { NAN, 0.0f, 0.0f, 1.0f });
		CHECK(drawing.GetShapeCount() == 0);
		CHECK(drawing.GetTriangles().empty());

		// From top to bottom: the top corners red, the bottom ones blue
		drawing.DrawGradient({ 0.0f, 0.0f }, { 10.0f, 10.0f }, kRed, kBlue);
		for (const auto& corner : drawing.GetTriangles())
		{
			CHECK(corner.color.x == (corner.position.y == 0.0f ? 1.0f : 0.0f));
			CHECK(corner.color.w == (corner.position.y == 0.0f ? 1.0f : 0.5f));
		}

		// From left to right
		drawing.Clear();
		drawing.DrawGradient({ 0.0f, 0.0f }, { 10.0f, 10.0f }, kRed, kBlue, true);
		for (const auto& corner : drawing.GetTriangles())
		{
			CHECK(corner.color.z == (corner.position.x == 0.0f ? 0.0f : 1.0f));
		}
	}

	TEST_CASE("an outline is the border inside its rectangle, nothing drawn twice")
	{
		Drawn drawn;
		auto& drawing = drawn.drawing;

		drawing.DrawOutline({ 0.0f, 0.0f }, { 100.0f, 50.0f }, 4.0f, kRed);
		CHECK(TriangleCount(drawing) == 8);
		CHECK(Area(drawing) == doctest::Approx(100.0f * 50.0f - 92.0f * 42.0f));
		CHECK(Bounds(drawing).z == 100.0f);
		CHECK(Bounds(drawing).w == 50.0f);

		// Half its height at most: the top and the bottom fill it
		drawing.Clear();
		drawing.DrawOutline({ 0.0f, 0.0f }, { 100.0f, 10.0f }, 30.0f, kRed);
		CHECK(TriangleCount(drawing) == 4);
		CHECK(Area(drawing) == doctest::Approx(1000.0f));
	}

	TEST_CASE("a line, and a polyline mitred at its joints")
	{
		Drawn drawn;
		auto& drawing = drawn.drawing;

		// Square ends on its points
		drawing.DrawLine({ 0.0f, 0.0f }, { 10.0f, 0.0f }, 2.0f, kRed);
		CHECK(TriangleCount(drawing) == 2);
		CHECK(Area(drawing) == doctest::Approx(20.0f));
		CHECK(Bounds(drawing).x == doctest::Approx(0.0f));
		CHECK(Bounds(drawing).z == doctest::Approx(10.0f));
		CHECK(Bounds(drawing).y == doctest::Approx(-1.0f));

		// A right angle, mitred: its corner a point, its area its length times its width, nothing overlapping
		drawing.Clear();
		drawing.DrawPolyline({ { { 0.0f, 0.0f } }, { { 10.0f, 0.0f } }, { { 10.0f, 10.0f } } }, 2.0f, kRed);
		CHECK(TriangleCount(drawing) == 4);
		CHECK(Area(drawing) == doctest::Approx(40.0f));
		CHECK(Bounds(drawing).z == doctest::Approx(11.0f));
		CHECK(Bounds(drawing).y == doctest::Approx(-1.0f));

		// Closed, a square frame
		drawing.Clear();
		drawing.DrawPolyline({ { { 0.0f, 0.0f } }, { { 10.0f, 0.0f } }, { { 10.0f, 10.0f } }, { { 0.0f, 10.0f } } }, 2.0f, kRed, true);
		CHECK(TriangleCount(drawing) == 8);
		CHECK(Area(drawing) == doctest::Approx(80.0f));
		CHECK(Bounds(drawing).x == doctest::Approx(-1.0f));
		CHECK(Bounds(drawing).w == doctest::Approx(11.0f));

		// Its last point at its first: the same frame
		drawing.Clear();
		drawing.DrawPolyline({ { { 0.0f, 0.0f } }, { { 10.0f, 0.0f } }, { { 10.0f, 10.0f } }, { { 0.0f, 10.0f } }, { { 0.0f, 0.0f } } }, 2.0f, kRed, true);
		CHECK(Area(drawing) == doctest::Approx(80.0f));

		// Its own width at each point: 2 to 6 along 10 units
		drawing.Clear();
		drawing.DrawPolyline({ { { 0.0f, 0.0f }, 2.0f }, { { 10.0f, 0.0f }, 6.0f } }, 1.0f, kRed);
		CHECK(Area(drawing) == doctest::Approx(40.0f));
		CHECK(Bounds(drawing).w == doctest::Approx(3.0f));

		// A point at the place of the one before is left out; fewer than two points draw nothing
		drawing.Clear();
		drawing.DrawPolyline({ { { 0.0f, 0.0f } }, { { 0.0f, 0.0f } }, { { 10.0f, 0.0f } } }, 2.0f, kRed);
		CHECK(TriangleCount(drawing) == 2);
		drawing.Clear();
		drawing.DrawPolyline({ { { 5.0f, 5.0f } }, { { 5.0f, 5.0f } } }, 2.0f, kRed);
		drawing.DrawPolyline({}, 2.0f, kRed);
		drawing.DrawLine({ 0.0f, 0.0f }, { 10.0f, 0.0f }, 0.0f, kRed);
		CHECK(drawing.GetShapeCount() == 0);
	}

	TEST_CASE("a corner too sharp to mitre is cut square across")
	{
		Drawn drawn;
		auto& drawing = drawn.drawing;

		// Turning back by 170 degrees: a mitre would reach about 23 half widths away
		const float angle = 10.0f * std::numbers::pi_v<float> / 180.0f;
		drawing.DrawPolyline({ { { 0.0f, 0.0f } }, { { 20.0f, 0.0f } }, { { 20.0f - 20.0f * std::cos(angle), 20.0f * std::sin(angle) } } }, 2.0f, kRed);
		CHECK(TriangleCount(drawing) == 5); // Two segments and the bevel
		CHECK(Bounds(drawing).z < 21.01f); // Nothing past the corner's width

		// Turning back on itself
		drawing.Clear();
		drawing.DrawPolyline({ { { 0.0f, 0.0f } }, { { 20.0f, 0.0f } }, { { 5.0f, 0.0f } } }, 2.0f, kRed);
		CHECK(TriangleCount(drawing) == 5);
		CHECK(Bounds(drawing).z == doctest::Approx(20.0f));
	}

	TEST_CASE("circles and rounded rectangles")
	{
		Drawn drawn;
		auto& drawing = drawn.drawing;

		drawing.DrawCircle({ 50.0f, 50.0f }, 20.0f, kRed);
		CHECK(TriangleCount(drawing) >= 12);
		CHECK(Area(drawing) == doctest::Approx(std::numbers::pi_v<float> * 400.0f).epsilon(0.02));
		CHECK(Bounds(drawing).z == doctest::Approx(70.0f));

		drawing.Clear();
		drawing.DrawCircle({ 0.0f, 0.0f }, 10.0f, kRed, 3);
		CHECK(TriangleCount(drawing) == 3);
		drawing.Clear();
		drawing.DrawCircle({ 0.0f, 0.0f }, 1000.0f, kRed);
		CHECK(TriangleCount(drawing) == static_cast<size_t>(CDrawing::kMaxCircleSegments));

		// Its corners rounded: the rectangle less what the corners leave out
		drawing.Clear();
		drawing.DrawRoundedRect({ 0.0f, 0.0f }, { 100.0f, 60.0f }, 10.0f, kRed);
		CHECK(Area(drawing) == doctest::Approx(6000.0f - (4.0f - std::numbers::pi_v<float>) * 100.0f).epsilon(0.005));
		CHECK(Bounds(drawing).x == doctest::Approx(0.0f));
		CHECK(Bounds(drawing).w == doctest::Approx(60.0f));

		// A radius of half its height at most: a capsule; none, a rectangle
		drawing.Clear();
		drawing.DrawRoundedRect({ 0.0f, 0.0f }, { 100.0f, 20.0f }, 50.0f, kRed);
		CHECK(Area(drawing) == doctest::Approx(80.0f * 20.0f + std::numbers::pi_v<float> * 100.0f).epsilon(0.005));
		drawing.Clear();
		drawing.DrawRoundedRect({ 0.0f, 0.0f }, { 100.0f, 20.0f }, 0.0f, kRed);
		CHECK(TriangleCount(drawing) == 2);
		CHECK(drawing.GetShapeCount() == 1);
	}

	TEST_CASE("the shapes add up until they are cleared")
	{
		Drawn drawn;
		auto& drawing = drawn.drawing;

		drawing.DrawRect({ 0.0f, 0.0f }, { 10.0f, 10.0f }, kRed);
		drawing.DrawLine({ 0.0f, 0.0f }, { 10.0f, 10.0f }, 1.0f, kBlue);
		drawing.DrawCircle({ 5.0f, 5.0f }, 3.0f, kRed);
		CHECK(drawing.GetShapeCount() == 3);

		drawing.Clear();
		CHECK(drawing.GetShapeCount() == 0);
		CHECK(drawing.GetTriangles().empty());
	}

	TEST_CASE("a script draws, and a drawing is kept in a scene without its shapes")
	{
		Drawn drawn;
		sol::state state;
		OvCore::Scripting::LuaApi::OpenLibraries(state);
		OvCore::Scripting::LuaApi::Bind(state);
		state["drawing"] = &drawn.drawing;

		state.script(R"(
			drawing:DrawRect(0, 0, 10, 10, Vector4.new(1, 0, 0, 1))
			drawing:DrawGradient(0, 0, 10, 10, Vector4.new(1, 0, 0, 1), Vector4.new(0, 0, 1, 1), true)
			drawing:DrawOutline(0, 0, 10, 10, 1, Vector4.new(1, 1, 1, 1))
			drawing:DrawLine(0, 0, 10, 10, 2, Vector4.new(1, 1, 1, 1))
			drawing:DrawPolyline({ Vector2.new(0, 0), { x = 10, y = 0, w = 4 }, Vector2.new(10, 10) }, 2, Vector4.new(1, 1, 1, 1), true)
			drawing:DrawCircle(5, 5, 3, Vector4.new(1, 1, 1, 1))
			drawing:DrawCircle(5, 5, 3, Vector4.new(1, 1, 1, 1), 6)
			drawing:DrawRoundedRect(0, 0, 20, 10, 3, Vector4.new(1, 1, 1, 1))
			count = drawing:GetShapeCount()

			local function fails(f) local ok, e = pcall(f) return not ok and tostring(e) or "" end
			badPoint = fails(function() drawing:DrawPolyline({ Vector2.new(0, 0), 5 }, 2, Vector4.new(1, 1, 1, 1)) end)
			noY = fails(function() drawing:DrawPolyline({ Vector2.new(0, 0), { x = 3 } }, 2, Vector4.new(1, 1, 1, 1)) end)
			drawing:Clear()
			cleared = drawing:GetShapeCount()
		)");

		CHECK(state.get<int>("count") == 8);
		CHECK(state.get<std::string>("badPoint").find("point 2 is a Vector2, or a table with x, y and w") != std::string::npos);
		CHECK(state.get<std::string>("noY").find("point 2 has no x or no y") != std::string::npos);
		CHECK(state.get<int>("cleared") == 0);

		// Saved and loaded with its scene, it comes back empty: its scripts draw its shapes
		OvCore::SceneSystem::SceneManager manager;
		auto& panel = manager.GetCurrentScene()->CreateActor("Panel");
		panel.AddComponent<CDrawing>().DrawRect({ 0.0f, 0.0f }, { 10.0f, 10.0f }, kRed);
		const uint64_t guid = panel.GetGUID();

		tinyxml2::XMLDocument document;
		REQUIRE(document.Parse(OvCore::SceneSystem::SceneHistory::SerializeScene(*manager.GetCurrentScene()).c_str()) == tinyxml2::XML_SUCCESS);
		REQUIRE(manager.LoadSceneFromMemory(document));
		auto* loaded = manager.GetCurrentScene()->FindActorByGUID(guid);
		REQUIRE(loaded != nullptr);
		REQUIRE(loaded->GetComponent<CDrawing>() != nullptr);
		CHECK(loaded->GetComponent<CDrawing>()->GetShapeCount() == 0);
	}
}
