/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <limits>
#include <map>

#include <OvRendering/Geometry/SkinGeometry.h>

namespace
{
	using OvMaths::FVector3;
	using OvRendering::Geometry::SkinPart;
	using OvRendering::Geometry::SkinPoint;
	using OvRendering::Geometry::SkinReach;

	FVector3 GetPosition(const SkinPoint& p_point)
	{
		return { p_point.position[0], p_point.position[1], p_point.position[2] };
	}

	// The bone that carries a triangle the most, by the weights of its three points, none when no bone does
	std::optional<uint32_t> FindHeaviest(const std::vector<SkinPoint>& p_points, const std::array<uint32_t, 3>& p_triangle)
	{
		std::map<uint32_t, float> weights;

		for (const uint32_t index : p_triangle)
		{
			for (size_t i = 0; i < std::size(p_points[index].boneIDs); ++i)
			{
				weights[p_points[index].boneIDs[i]] += p_points[index].boneWeights[i];
			}
		}

		const auto heaviest = std::ranges::max_element(weights, {}, [](const auto& p_weight) { return p_weight.second; });

		return heaviest->second > 0.0f ? std::optional{ heaviest->first } : std::nullopt;
	}

	// The ball around some points: its center is that of the box around them
	SkinReach Surround(std::optional<uint32_t> p_bone, const std::vector<FVector3>& p_positions)
	{
		constexpr float kFarthest = std::numeric_limits<float>::max();
		FVector3 lowest{ kFarthest, kFarthest, kFarthest };
		FVector3 highest = lowest * -1.0f;

		for (const auto& position : p_positions)
		{
			lowest = { std::min(lowest.x, position.x), std::min(lowest.y, position.y), std::min(lowest.z, position.z) };
			highest = { std::max(highest.x, position.x), std::max(highest.y, position.y), std::max(highest.z, position.z) };
		}

		SkinReach reach{ .bone = p_bone, .center = (lowest + highest) * 0.5f };

		for (const auto& position : p_positions)
		{
			reach.radius = std::max(reach.radius, FVector3::Distance(position, reach.center));
		}

		return reach;
	}

	std::vector<SkinReach> FindReaches(const std::vector<SkinPoint>& p_points, const std::vector<uint32_t>& p_indices)
	{
		std::map<std::optional<uint32_t>, std::vector<FVector3>> carried;

		for (const uint32_t index : p_indices)
		{
			const auto& point = p_points[index];
			bool alone = true;

			for (size_t i = 0; i < std::size(point.boneIDs); ++i)
			{
				if (point.boneWeights[i] > 0.0f)
				{
					carried[point.boneIDs[i]].push_back(GetPosition(point));
					alone = false;
				}
			}

			if (alone)
			{
				carried[std::nullopt].push_back(GetPosition(point));
			}
		}

		std::vector<SkinReach> reaches;
		reaches.reserve(carried.size());

		for (const auto& [bone, positions] : carried)
		{
			reaches.push_back(Surround(bone, positions));
		}

		return reaches;
	}
}

std::vector<OvRendering::Geometry::SkinPart> OvRendering::Geometry::DivideSkin(
	const std::vector<SkinPoint>& p_points,
	const std::vector<uint32_t>& p_indices
)
{
	std::map<std::optional<uint32_t>, std::vector<uint32_t>> triangles;

	for (size_t i = 0; i + 2 < p_indices.size(); i += 3)
	{
		const std::array<uint32_t, 3> triangle{ p_indices[i], p_indices[i + 1], p_indices[i + 2] };
		auto& indices = triangles[FindHeaviest(p_points, triangle)];
		indices.insert(indices.end(), triangle.begin(), triangle.end());
	}

	std::vector<SkinPart> parts;
	parts.reserve(triangles.size());

	for (auto& [bone, indices] : triangles)
	{
		auto& part = parts.emplace_back();
		part.points = indices;
		std::ranges::sort(part.points);
		part.points.erase(std::unique(part.points.begin(), part.points.end()), part.points.end());
		part.points.shrink_to_fit();
		part.reaches = FindReaches(p_points, part.points);
		part.indices = std::move(indices);
		part.indices.shrink_to_fit();
	}

	return parts;
}
