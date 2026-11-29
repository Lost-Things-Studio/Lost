/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstddef>

#include <OvMaths/FVector2.h>

/**
* The geometry of the animation graph editor's canvas, without drawing: where the graph's points fall on the screen,
* what the mouse is over, where the arrows run. The graph's units are the screen's pixels at a zoom of 1
*/
namespace OvEditor::Utils::GraphCanvas
{
	constexpr float kStateWidth = 160.0f;
	constexpr float kStateHeight = 44.0f;
	constexpr float kMinZoom = 0.25f;
	constexpr float kMaxZoom = 2.5f;
	constexpr float kArrowOffset = 7.0f; // How far apart the arrows of two states going to each other run
	constexpr float kLoopRadius = 14.0f; // The loop of a state going to itself

	/**
	* What the canvas shows: the graph's point at the canvas' origin, and the zoom
	*/
	struct View
	{
		OvMaths::FVector2 origin; // On the screen: the canvas' top left corner
		OvMaths::FVector2 offset; // In the graph: where the origin looks
		float zoom = 1.0f;
	};

	/**
	* A state's box, in the graph's units
	*/
	struct Box
	{
		OvMaths::FVector2 center;
		OvMaths::FVector2 halfSize = OvMaths::FVector2(kStateWidth * 0.5f, kStateHeight * 0.5f);
	};

	struct Segment
	{
		OvMaths::FVector2 start;
		OvMaths::FVector2 end;
	};

	/**
	* A graph point on the screen
	* @param p_view
	* @param p_point
	*/
	OvMaths::FVector2 ToScreen(const View& p_view, const OvMaths::FVector2& p_point);

	/**
	* A screen point in the graph
	* @param p_view
	* @param p_point
	*/
	OvMaths::FVector2 ToGraph(const View& p_view, const OvMaths::FVector2& p_point);

	/**
	* The view zoomed by a factor, within kMinZoom and kMaxZoom, the graph point under p_screenPoint staying under it
	* @param p_view
	* @param p_screenPoint
	* @param p_factor
	*/
	View ZoomAt(const View& p_view, const OvMaths::FVector2& p_screenPoint, float p_factor);

	/**
	* The view that shows every point given, with a margin, centred, at a zoom of at most 1
	* @param p_view
	* @param p_size (of the canvas, on the screen)
	* @param p_min (of the points, in the graph)
	* @param p_max
	*/
	View Frame(const View& p_view, const OvMaths::FVector2& p_size, const OvMaths::FVector2& p_min, const OvMaths::FVector2& p_max);

	/**
	* Whether a point lies in a box, its edges included
	* @param p_box
	* @param p_point
	*/
	bool Contains(const Box& p_box, const OvMaths::FVector2& p_point);

	/**
	* Where the line from a box's centre toward a point leaves the box; its centre when the point is the centre
	* @param p_box
	* @param p_toward
	*/
	OvMaths::FVector2 BorderPoint(const Box& p_box, const OvMaths::FVector2& p_toward);

	/**
	* The arrow from a box to another, from border to border. When the two states go to each other, each arrow runs
	* kArrowOffset to its own left, so that both show
	* @param p_from
	* @param p_to
	* @param p_reciprocal
	*/
	Segment MakeArrow(const Box& p_from, const Box& p_to, bool p_reciprocal);

	/**
	* The centre of the loop of a state going to itself, above its box
	* @param p_box
	*/
	OvMaths::FVector2 LoopCenter(const Box& p_box);

	/**
	* The distance from a point to a segment
	* @param p_point
	* @param p_segment
	*/
	float DistanceToSegment(const OvMaths::FVector2& p_point, const Segment& p_segment);

	/**
	* Where the editor places the p_index-th state of a layer that has no position: a grid, four states a row
	* @param p_index
	*/
	OvMaths::FVector2 GridPosition(size_t p_index);

	/**
	* Where the editor places "Any State" when it has no position: above the grid's first state
	*/
	OvMaths::FVector2 AnyStatePosition();
}
