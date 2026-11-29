/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <cmath>

#include <doctest/doctest.h>

#include <OvEditor/Utils/GraphCanvas.h>

using OvMaths::FVector2;
namespace GraphCanvas = OvEditor::Utils::GraphCanvas;

namespace
{
	bool Near(const FVector2& p_a, const FVector2& p_b, float p_tolerance = 1e-3f)
	{
		return std::abs(p_a.x - p_b.x) <= p_tolerance && std::abs(p_a.y - p_b.y) <= p_tolerance;
	}

	GraphCanvas::Box BoxAt(float p_x, float p_y)
	{
		return { FVector2(p_x, p_y) };
	}
}

TEST_SUITE("Graph canvas")
{
	TEST_CASE("a point goes to the screen and back through the view's offset and zoom")
	{
		GraphCanvas::View view;
		view.origin = FVector2(100.0f, 50.0f);
		view.offset = FVector2(-20.0f, 10.0f);
		view.zoom = 2.0f;

		CHECK(Near(GraphCanvas::ToScreen(view, FVector2(-20.0f, 10.0f)), FVector2(100.0f, 50.0f)));
		CHECK(Near(GraphCanvas::ToScreen(view, FVector2(0.0f, 0.0f)), FVector2(140.0f, 30.0f)));

		const FVector2 point(37.5f, -12.25f);
		CHECK(Near(GraphCanvas::ToGraph(view, GraphCanvas::ToScreen(view, point)), point));
	}

	TEST_CASE("zooming keeps the point under the mouse, within the zoom's limits")
	{
		GraphCanvas::View view;
		view.origin = FVector2(10.0f, 20.0f);
		view.offset = FVector2(5.0f, -5.0f);

		const FVector2 mouse(300.0f, 200.0f);
		const FVector2 under = GraphCanvas::ToGraph(view, mouse);

		const auto zoomed = GraphCanvas::ZoomAt(view, mouse, 1.5f);
		CHECK(zoomed.zoom == doctest::Approx(1.5f));
		CHECK(Near(GraphCanvas::ToGraph(zoomed, mouse), under));

		CHECK(GraphCanvas::ZoomAt(view, mouse, 100.0f).zoom == doctest::Approx(GraphCanvas::kMaxZoom));
		CHECK(GraphCanvas::ZoomAt(view, mouse, 0.001f).zoom == doctest::Approx(GraphCanvas::kMinZoom));
		CHECK(Near(GraphCanvas::ToGraph(GraphCanvas::ZoomAt(view, mouse, 100.0f), mouse), under));
	}

	TEST_CASE("framing centres the points and fits them, never past a zoom of 1")
	{
		GraphCanvas::View view;
		view.origin = FVector2(0.0f, 0.0f);

		// Small: the zoom stays at 1, the centre in the middle
		const FVector2 size(800.0f, 600.0f);
		auto framed = GraphCanvas::Frame(view, size, FVector2(-100.0f, -50.0f), FVector2(100.0f, 50.0f));
		CHECK(framed.zoom == doctest::Approx(1.0f));
		CHECK(Near(GraphCanvas::ToScreen(framed, FVector2(0.0f, 0.0f)), FVector2(400.0f, 300.0f)));

		// Large: smaller than 1, and every point in view
		framed = GraphCanvas::Frame(view, size, FVector2(0.0f, 0.0f), FVector2(2000.0f, 400.0f));
		CHECK(framed.zoom < 1.0f);
		const FVector2 min = GraphCanvas::ToScreen(framed, FVector2(0.0f, 0.0f));
		const FVector2 max = GraphCanvas::ToScreen(framed, FVector2(2000.0f, 400.0f));
		CHECK(min.x >= 0.0f);
		CHECK(min.y >= 0.0f);
		CHECK(max.x <= size.x);
		CHECK(max.y <= size.y);
	}

	TEST_CASE("a box holds the points inside it and on its edges")
	{
		const auto box = BoxAt(10.0f, 20.0f);
		CHECK(GraphCanvas::Contains(box, FVector2(10.0f, 20.0f)));
		CHECK(GraphCanvas::Contains(box, FVector2(10.0f + GraphCanvas::kStateWidth * 0.5f, 20.0f)));
		CHECK(GraphCanvas::Contains(box, FVector2(10.0f, 20.0f - GraphCanvas::kStateHeight * 0.5f)));
		CHECK_FALSE(GraphCanvas::Contains(box, FVector2(10.0f + GraphCanvas::kStateWidth * 0.5f + 0.5f, 20.0f)));
		CHECK_FALSE(GraphCanvas::Contains(box, FVector2(10.0f, 20.0f + GraphCanvas::kStateHeight * 0.5f + 0.5f)));
	}

	TEST_CASE("an arrow runs from border to border, and two arrows between the same states run apart")
	{
		const auto from = BoxAt(0.0f, 0.0f);
		const auto to = BoxAt(400.0f, 0.0f);

		// Along x: from the right edge of one to the left edge of the other
		const auto arrow = GraphCanvas::MakeArrow(from, to, false);
		CHECK(Near(arrow.start, FVector2(GraphCanvas::kStateWidth * 0.5f, 0.0f)));
		CHECK(Near(arrow.end, FVector2(400.0f - GraphCanvas::kStateWidth * 0.5f, 0.0f)));

		// Along y, the box being wider than tall: the top and bottom edges
		const auto down = GraphCanvas::MakeArrow(from, BoxAt(0.0f, 300.0f), false);
		CHECK(Near(down.start, FVector2(0.0f, GraphCanvas::kStateHeight * 0.5f)));
		CHECK(Near(down.end, FVector2(0.0f, 300.0f - GraphCanvas::kStateHeight * 0.5f)));

		// Going to each other: each to its own left, so on either side of the line between the centres
		const auto there = GraphCanvas::MakeArrow(from, to, true);
		const auto back = GraphCanvas::MakeArrow(to, from, true);
		CHECK(there.start.y == doctest::Approx(-GraphCanvas::kArrowOffset));
		CHECK(back.start.y == doctest::Approx(GraphCanvas::kArrowOffset));
		CHECK(there.start.x == doctest::Approx(GraphCanvas::kStateWidth * 0.5f));
		CHECK(back.end.x == doctest::Approx(GraphCanvas::kStateWidth * 0.5f));
	}

	TEST_CASE("a border point toward the centre itself is the centre")
	{
		const auto box = BoxAt(3.0f, 4.0f);
		CHECK(Near(GraphCanvas::BorderPoint(box, FVector2(3.0f, 4.0f)), FVector2(3.0f, 4.0f)));

		// Toward a corner far away: on the edge that line crosses first
		const FVector2 point = GraphCanvas::BorderPoint(box, FVector2(3.0f + 1000.0f, 4.0f + 1000.0f));
		CHECK(point.y == doctest::Approx(4.0f + GraphCanvas::kStateHeight * 0.5f));
		CHECK(point.x == doctest::Approx(3.0f + GraphCanvas::kStateHeight * 0.5f));
	}

	TEST_CASE("the distance to a segment is to its closest point, its ends included")
	{
		const GraphCanvas::Segment segment{ FVector2(0.0f, 0.0f), FVector2(10.0f, 0.0f) };
		CHECK(GraphCanvas::DistanceToSegment(FVector2(5.0f, 3.0f), segment) == doctest::Approx(3.0f));
		CHECK(GraphCanvas::DistanceToSegment(FVector2(-3.0f, 4.0f), segment) == doctest::Approx(5.0f));
		CHECK(GraphCanvas::DistanceToSegment(FVector2(13.0f, -4.0f), segment) == doctest::Approx(5.0f));

		// A segment of no length: the distance to its point
		const GraphCanvas::Segment point{ FVector2(1.0f, 1.0f), FVector2(1.0f, 1.0f) };
		CHECK(GraphCanvas::DistanceToSegment(FVector2(4.0f, 5.0f), point) == doctest::Approx(5.0f));
	}

	TEST_CASE("states without a position fall in a grid, Any State above it, a loop above its box")
	{
		CHECK(Near(GraphCanvas::GridPosition(0), FVector2(0.0f, 0.0f)));
		CHECK(Near(GraphCanvas::GridPosition(1), FVector2(220.0f, 0.0f)));
		CHECK(Near(GraphCanvas::GridPosition(3), FVector2(660.0f, 0.0f)));
		CHECK(Near(GraphCanvas::GridPosition(4), FVector2(0.0f, 110.0f)));
		CHECK(Near(GraphCanvas::GridPosition(9), FVector2(220.0f, 220.0f)));

		// No two boxes of the grid overlap
		CHECK(220.0f > GraphCanvas::kStateWidth);
		CHECK(110.0f > GraphCanvas::kStateHeight);

		// Any State above the first row, clear of it: the line from it to a state of the row goes through no other box
		const FVector2 any = GraphCanvas::AnyStatePosition();
		CHECK(any.y + GraphCanvas::kStateHeight * 0.5f < GraphCanvas::GridPosition(0).y - GraphCanvas::kStateHeight * 0.5f);
		for (size_t target = 0; target < 4; ++target)
		{
			const FVector2 end = GraphCanvas::GridPosition(target);
			for (size_t other = 0; other < 4; ++other)
			{
				const auto box = BoxAt(GraphCanvas::GridPosition(other).x, GraphCanvas::GridPosition(other).y);
				bool crosses = false;
				for (int step = 0; step <= 200; ++step)
				{
					const float t = static_cast<float>(step) / 200.0f;
					crosses |= other != target && GraphCanvas::Contains(box, FVector2(any.x + (end.x - any.x) * t, any.y + (end.y - any.y) * t));
				}
				CHECK_FALSE(crosses);
			}
		}

		const auto box = BoxAt(0.0f, 0.0f);
		const FVector2 loop = GraphCanvas::LoopCenter(box);
		CHECK(loop.y + GraphCanvas::kLoopRadius > -GraphCanvas::kStateHeight * 0.5f - GraphCanvas::kLoopRadius);
		CHECK(loop.y < -GraphCanvas::kStateHeight * 0.5f);
	}
}
