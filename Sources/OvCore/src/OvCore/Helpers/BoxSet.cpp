/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>
#include <limits>

#include <OvDebug/Assertion.h>

#include <OvCore/Helpers/BoxSet.h>

using OvMaths::FQuaternion;
using OvMaths::FVector3;

namespace
{
	/**
	* How many times the nearest point of a capsule to a box is closed in on: within a thousandth of its length
	*/
	constexpr uint32_t kNearestRounds = 15;

	/**
	* How many times the place where a ball leaves a box is: within a thirty-thousandth of the way there
	*/
	constexpr uint32_t kWayOutRounds = 15;

	constexpr float kGolden = 0.618034f;

	std::array<FVector3, 3> ReadAxes(const FQuaternion& p_rotation)
	{
		return {
			FQuaternion::RotatePoint({ 1.0f, 0.0f, 0.0f }, p_rotation),
			FQuaternion::RotatePoint({ 0.0f, 1.0f, 0.0f }, p_rotation),
			FQuaternion::RotatePoint({ 0.0f, 0.0f, 1.0f }, p_rotation)
		};
	}

	std::array<float, 3> GoAlong(const std::array<float, 3>& p_from, const std::array<float, 3>& p_way, float p_share)
	{
		return { p_from[0] + p_way[0] * p_share, p_from[1] + p_way[1] * p_share, p_from[2] + p_way[2] * p_share };
	}
}

void OvCore::Helpers::BoxSet::Add(uint32_t p_group, const FVector3& p_center, const FQuaternion& p_rotation, const FVector3& p_halfExtents)
{
	GetGroup(p_group).boxes.push_back({ p_center, p_halfExtents, ReadAxes(p_rotation), FVector3::Length(p_halfExtents) });
	++m_boxCount;
}

void OvCore::Helpers::BoxSet::Place(uint32_t p_group, const FVector3& p_position, const FQuaternion& p_rotation)
{
	Group& group = GetGroup(p_group);

	group.position = p_position;
	group.axes = ReadAxes(p_rotation);
}

float OvCore::Helpers::BoxSet::GetDepth(const FVector3& p_from, const FVector3& p_to, float p_radius) const
{
	const FVector3 along = p_to - p_from;
	const float lengthSquare = FVector3::Dot(along, along);
	float deepest = 0.0f;

	for (const Group& group : m_groups)
	{
		const Point fromGroup = ToAxes(p_from - group.position, group.axes);
		const Point alongGroup = ToAxes(along, group.axes);
		const FVector3 from{ fromGroup[0], fromGroup[1], fromGroup[2] };
		const FVector3 way{ alongGroup[0], alongGroup[1], alongGroup[2] };

		for (const Box& box : group.boxes)
		{
			// Most of them are too far for it to be deeper in them than in another one
			const FVector3 start = from - box.center;
			const float share = lengthSquare > 0.0f ? std::clamp(-FVector3::Dot(start, way) / lengthSquare, 0.0f, 1.0f) : 0.0f;
			const FVector3 nearest = start + way * share;
			const float within = box.reach + p_radius - deepest;

			if (within > 0.0f && FVector3::Dot(nearest, nearest) < within * within)
			{
				deepest = std::max(deepest, p_radius - GetNearest(box, ToAxes(start, box.axes), ToAxes(way, box.axes)));
			}
		}
	}

	return deepest;
}

float OvCore::Helpers::BoxSet::GetWayOut(const FVector3& p_center, float p_radius, const FVector3& p_direction) const
{
	float goes = 0.0f;

	// What it meets on its way out of the others has to be left too. No box is met again once it is left, since none is hollow:
	// there are no more turns than boxes
	for (size_t turn = 0; turn < m_boxCount; ++turn)
	{
		const float before = goes;

		for (const Group& group : m_groups)
		{
			goes += GetWayOutOfGroup(group, p_center + p_direction * goes, p_radius, p_direction);
		}

		if (goes == before)
		{
			break;
		}
	}

	return goes;
}

float OvCore::Helpers::BoxSet::GetWayOutOfGroup(const Group& p_group, const FVector3& p_center, float p_radius, const FVector3& p_direction)
{
	const Point center = ToAxes(p_center - p_group.position, p_group.axes);
	const Point way = ToAxes(p_direction, p_group.axes);
	float goes = 0.0f;

	for (const Box& box : p_group.boxes)
	{
		const FVector3 from = FVector3{ center[0], center[1], center[2] } - box.center;
		const float within = box.reach + p_radius;

		// Most of them are too far to be worth a closer look
		if (FVector3::Dot(from, from) < within * within)
		{
			goes = std::max(goes, GetWayOutOf(box, ToAxes(from, box.axes), p_radius, ToAxes({ way[0], way[1], way[2] }, box.axes)));
		}
	}

	return goes;
}

OvCore::Helpers::BoxSet::Group& OvCore::Helpers::BoxSet::GetGroup(uint32_t p_group)
{
	OVASSERT(p_group < kMaxGroups, "A group of a BoxSet is below kMaxGroups");

	if (p_group >= m_groups.size())
	{
		m_groups.resize(p_group + 1);
	}

	return m_groups[p_group];
}

OvCore::Helpers::BoxSet::Point OvCore::Helpers::BoxSet::ToAxes(const FVector3& p_vector, const std::array<FVector3, 3>& p_axes)
{
	return { FVector3::Dot(p_vector, p_axes[0]), FVector3::Dot(p_vector, p_axes[1]), FVector3::Dot(p_vector, p_axes[2]) };
}

/**
* How far a point is from the skin of a box, below 0 within it. It is told from the middle of the box, in its axes
*/
float OvCore::Helpers::BoxSet::GetGap(const Box& p_box, const Point& p_point)
{
	const float outX = std::abs(p_point[0]) - p_box.halfExtents.x;
	const float outY = std::abs(p_point[1]) - p_box.halfExtents.y;
	const float outZ = std::abs(p_point[2]) - p_box.halfExtents.z;
	const float most = std::max({ outX, outY, outZ });

	if (most <= 0.0f)
	{
		return most;
	}

	const float x = std::max(outX, 0.0f);
	const float y = std::max(outY, 0.0f);
	const float z = std::max(outZ, 0.0f);

	return std::sqrt(x * x + y * y + z * z);
}

/**
* How near a segment comes to the skin of a box, below 0 within it. The gap only goes down then up along it: where it is the
* least is closed in on, by the golden section
*/
float OvCore::Helpers::BoxSet::GetNearest(const Box& p_box, const Point& p_from, const Point& p_way)
{
	float low = 0.0f;
	float high = 1.0f;
	float left = 1.0f - kGolden;
	float right = kGolden;
	float atLeft = GetGap(p_box, GoAlong(p_from, p_way, left));
	float atRight = GetGap(p_box, GoAlong(p_from, p_way, right));

	// Its ends are never looked at when it is closed in on
	float nearest = std::min(GetGap(p_box, p_from), GetGap(p_box, GoAlong(p_from, p_way, 1.0f)));

	for (uint32_t round = 0; round < kNearestRounds; ++round)
	{
		if (atLeft < atRight)
		{
			high = right;
			right = left;
			atRight = atLeft;
			left = high - (high - low) * kGolden;
			atLeft = GetGap(p_box, GoAlong(p_from, p_way, left));
		}
		else
		{
			low = left;
			left = right;
			atLeft = atRight;
			right = low + (high - low) * kGolden;
			atRight = GetGap(p_box, GoAlong(p_from, p_way, right));
		}
	}

	return std::min({ nearest, atLeft, atRight });
}

/**
* How far a ball goes along a way to be out of a box, 0 for one that is not in it. All is told from the middle of the box, in
* its axes
*/
float OvCore::Helpers::BoxSet::GetWayOutOf(const Box& p_box, const Point& p_center, float p_radius, const Point& p_way)
{
	if (GetGap(p_box, p_center) >= p_radius)
	{
		return 0.0f;
	}

	// It is out of it for sure where it is out of a box that is larger by its radius on each side
	const std::array<float, 3> halves = { p_box.halfExtents.x + p_radius, p_box.halfExtents.y + p_radius, p_box.halfExtents.z + p_radius };
	float out = std::numeric_limits<float>::max();

	for (size_t axis = 0; axis < 3; ++axis)
	{
		if (p_way[axis] != 0.0f)
		{
			out = std::min(out, (p_way[axis] > 0.0f ? halves[axis] - p_center[axis] : halves[axis] + p_center[axis]) / std::abs(p_way[axis]));
		}
	}

	float in = 0.0f;

	for (uint32_t round = 0; round < kWayOutRounds; ++round)
	{
		const float middle = (in + out) / 2.0f;
		(GetGap(p_box, GoAlong(p_center, p_way, middle)) < p_radius ? in : out) = middle;
	}

	return out;
}
