/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>

#include <OvEditor/Utils/GraphCanvas.h>

using OvMaths::FVector2;

namespace
{
	constexpr float kGridColumns = 4.0f;
	constexpr float kGridSpacingX = 220.0f;
	constexpr float kGridSpacingY = 110.0f;
	constexpr float kFrameMargin = 60.0f;
}

FVector2 OvEditor::Utils::GraphCanvas::ToScreen(const View& p_view, const FVector2& p_point)
{
	return FVector2(
		p_view.origin.x + (p_point.x - p_view.offset.x) * p_view.zoom,
		p_view.origin.y + (p_point.y - p_view.offset.y) * p_view.zoom
	);
}

FVector2 OvEditor::Utils::GraphCanvas::ToGraph(const View& p_view, const FVector2& p_point)
{
	return FVector2(
		p_view.offset.x + (p_point.x - p_view.origin.x) / p_view.zoom,
		p_view.offset.y + (p_point.y - p_view.origin.y) / p_view.zoom
	);
}

OvEditor::Utils::GraphCanvas::View OvEditor::Utils::GraphCanvas::ZoomAt(const View& p_view, const FVector2& p_screenPoint, float p_factor)
{
	const FVector2 anchor = ToGraph(p_view, p_screenPoint);

	View view = p_view;
	view.zoom = std::clamp(p_view.zoom * p_factor, kMinZoom, kMaxZoom);

	// The anchor stays under the point: origin + (anchor - offset) * zoom = point
	view.offset.x = anchor.x - (p_screenPoint.x - view.origin.x) / view.zoom;
	view.offset.y = anchor.y - (p_screenPoint.y - view.origin.y) / view.zoom;
	return view;
}

OvEditor::Utils::GraphCanvas::View OvEditor::Utils::GraphCanvas::Frame(const View& p_view, const FVector2& p_size, const FVector2& p_min, const FVector2& p_max)
{
	const float width = std::max(p_max.x - p_min.x, 1.0f) + kFrameMargin * 2.0f;
	const float height = std::max(p_max.y - p_min.y, 1.0f) + kFrameMargin * 2.0f;

	View view = p_view;
	view.zoom = std::clamp(std::min(p_size.x / width, p_size.y / height), kMinZoom, 1.0f);

	// The points' centre at the canvas' centre
	const FVector2 center((p_min.x + p_max.x) * 0.5f, (p_min.y + p_max.y) * 0.5f);
	view.offset.x = center.x - p_size.x * 0.5f / view.zoom;
	view.offset.y = center.y - p_size.y * 0.5f / view.zoom;
	return view;
}

bool OvEditor::Utils::GraphCanvas::Contains(const Box& p_box, const FVector2& p_point)
{
	return
		std::abs(p_point.x - p_box.center.x) <= p_box.halfSize.x &&
		std::abs(p_point.y - p_box.center.y) <= p_box.halfSize.y;
}

FVector2 OvEditor::Utils::GraphCanvas::BorderPoint(const Box& p_box, const FVector2& p_toward)
{
	const float dx = p_toward.x - p_box.center.x;
	const float dy = p_toward.y - p_box.center.y;
	if (dx == 0.0f && dy == 0.0f)
	{
		return p_box.center;
	}

	// The side the line crosses first: the smaller scale that reaches an edge
	const float scaleX = dx != 0.0f ? p_box.halfSize.x / std::abs(dx) : INFINITY;
	const float scaleY = dy != 0.0f ? p_box.halfSize.y / std::abs(dy) : INFINITY;
	const float scale = std::min(scaleX, scaleY);
	return FVector2(p_box.center.x + dx * scale, p_box.center.y + dy * scale);
}

OvEditor::Utils::GraphCanvas::Segment OvEditor::Utils::GraphCanvas::MakeArrow(const Box& p_from, const Box& p_to, bool p_reciprocal)
{
	FVector2 shift(0.0f, 0.0f);
	if (p_reciprocal)
	{
		const float dx = p_to.center.x - p_from.center.x;
		const float dy = p_to.center.y - p_from.center.y;
		const float length = std::sqrt(dx * dx + dy * dy);
		if (length > 0.0f)
		{
			// The left of the direction, on a screen whose y goes down
			shift = FVector2(dy / length * kArrowOffset, -dx / length * kArrowOffset);
		}
	}

	Box from = p_from;
	Box to = p_to;
	from.center = FVector2(from.center.x + shift.x, from.center.y + shift.y);
	to.center = FVector2(to.center.x + shift.x, to.center.y + shift.y);

	return { BorderPoint(from, to.center), BorderPoint(to, from.center) };
}

FVector2 OvEditor::Utils::GraphCanvas::LoopCenter(const Box& p_box)
{
	return FVector2(p_box.center.x + p_box.halfSize.x * 0.5f, p_box.center.y - p_box.halfSize.y - kLoopRadius * 0.6f);
}

float OvEditor::Utils::GraphCanvas::DistanceToSegment(const FVector2& p_point, const Segment& p_segment)
{
	const float dx = p_segment.end.x - p_segment.start.x;
	const float dy = p_segment.end.y - p_segment.start.y;
	const float lengthSquared = dx * dx + dy * dy;

	float t = 0.0f;
	if (lengthSquared > 0.0f)
	{
		t = std::clamp(((p_point.x - p_segment.start.x) * dx + (p_point.y - p_segment.start.y) * dy) / lengthSquared, 0.0f, 1.0f);
	}

	const float closestX = p_segment.start.x + dx * t - p_point.x;
	const float closestY = p_segment.start.y + dy * t - p_point.y;
	return std::sqrt(closestX * closestX + closestY * closestY);
}

FVector2 OvEditor::Utils::GraphCanvas::GridPosition(size_t p_index)
{
	const float index = static_cast<float>(p_index);
	const float column = std::fmod(index, kGridColumns);
	const float row = std::floor(index / kGridColumns);
	return FVector2(column * kGridSpacingX, row * kGridSpacingY);
}

FVector2 OvEditor::Utils::GraphCanvas::AnyStatePosition()
{
	// Above the first row: its arrows to the row's states cross no other box of it
	return FVector2(0.0f, -kGridSpacingY);
}
