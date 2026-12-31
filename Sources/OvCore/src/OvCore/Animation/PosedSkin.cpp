/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include <OvCore/Animation/PosedSkin.h>
#include <OvMaths/FVector4.h>

namespace
{
	using OvMaths::FMatrix4;
	using OvMaths::FVector3;
	using OvMaths::FVector4;
	using OvRendering::Geometry::SkinGeometry;
	using OvRendering::Geometry::SkinPoint;

	using Double3 = std::array<double, 3>;

	// How far out of a triangle a ray may pass and still meet it, as a share of the triangle: one that goes through an edge
	// meets at least one of its two triangles
	constexpr double kEdgeShare = 1e-7;

	// How near each other two hits are the same one, met on the edge of two triangles, as a share of the ray
	constexpr double kSameShare = 1e-7;

	Double3 Subtract(const Double3& p_left, const Double3& p_right)
	{
		return { p_left[0] - p_right[0], p_left[1] - p_right[1], p_left[2] - p_right[2] };
	}

	double Dot(const Double3& p_left, const Double3& p_right)
	{
		return p_left[0] * p_right[0] + p_left[1] * p_right[1] + p_left[2] * p_right[2];
	}

	Double3 Cross(const Double3& p_left, const Double3& p_right)
	{
		return {
			p_left[1] * p_right[2] - p_left[2] * p_right[1],
			p_left[2] * p_right[0] - p_left[0] * p_right[2],
			p_left[0] * p_right[1] - p_left[1] * p_right[0]
		};
	}

	Double3 ToDouble(const FVector3& p_vector)
	{
		return { p_vector.x, p_vector.y, p_vector.z };
	}

	FVector3 ToXYZ(const FVector4& p_vector)
	{
		return { p_vector.x, p_vector.y, p_vector.z };
	}

	// The place of a point in a pose, as ComputeSkinningMatrix has it in the shaders. Every point of a skin goes by here: the
	// products are written out, which takes a quarter less time than those of FMatrix4
	FVector3 PosePoint(const SkinPoint& p_point, std::span<const FMatrix4> p_bones)
	{
		const auto& rest = p_point.position;
		FVector3 posed{ 0.0f, 0.0f, 0.0f };
		float total = 0.0f;

		for (size_t i = 0; i < std::size(p_point.boneIDs); ++i)
		{
			const float weight = p_point.boneWeights[i];

			if (weight > 0.0f && p_point.boneIDs[i] < p_bones.size())
			{
				const float* bone = p_bones[p_point.boneIDs[i]].data;
				posed.x += weight * (bone[0] * rest[0] + bone[1] * rest[1] + bone[2] * rest[2] + bone[3]);
				posed.y += weight * (bone[4] * rest[0] + bone[5] * rest[1] + bone[6] * rest[2] + bone[7]);
				posed.z += weight * (bone[8] * rest[0] + bone[9] * rest[1] + bone[10] * rest[2] + bone[11]);
				total += weight;
			}
		}

		if (total <= 0.0f)
		{
			return { rest[0], rest[1], rest[2] };
		}

		return { posed.x / total, posed.y / total, posed.z / total };
	}

	// The bone that carries a point of a triangle the most, by how much each corner has in it
	std::optional<uint32_t> FindBone(const std::array<const SkinPoint*, 3>& p_corners, const std::array<double, 3>& p_shares)
	{
		std::optional<uint32_t> heaviest;
		double most = 0.0;

		for (const auto* corner : p_corners)
		{
			for (const uint32_t bone : corner->boneIDs)
			{
				double weight = 0.0;

				for (size_t i = 0; i < p_corners.size(); ++i)
				{
					for (size_t j = 0; j < std::size(p_corners[i]->boneIDs); ++j)
					{
						weight += p_corners[i]->boneIDs[j] == bone ? p_shares[i] * p_corners[i]->boneWeights[j] : 0.0;
					}
				}

				if (weight > most)
				{
					heaviest = bone;
					most = weight;
				}
			}
		}

		return heaviest;
	}

	// Whether a segment comes in a box
	bool MeetsBox(const Double3& p_origin, const Double3& p_way, const FVector3& p_lowest, const FVector3& p_highest)
	{
		const Double3 lowest = ToDouble(p_lowest), highest = ToDouble(p_highest);
		double from = 0.0, to = 1.0;

		for (size_t axis = 0; axis < 3; ++axis)
		{
			if (p_way[axis] == 0.0)
			{
				if (p_origin[axis] < lowest[axis] || p_origin[axis] > highest[axis])
				{
					return false;
				}

				continue;
			}

			const double first = (lowest[axis] - p_origin[axis]) / p_way[axis];
			const double second = (highest[axis] - p_origin[axis]) / p_way[axis];
			from = std::max(from, std::min(first, second));
			to = std::min(to, std::max(first, second));
		}

		return from <= to;
	}
}

void OvCore::Animation::PosedSkin::Pose(std::span<const SkinGeometry> p_geometries, std::span<const FMatrix4> p_bones)
{
	m_meshes.resize(p_geometries.size());

	for (size_t i = 0; i < p_geometries.size(); ++i)
	{
		auto& mesh = m_meshes[i];
		mesh.geometry = &p_geometries[i];
		mesh.positions.resize(p_geometries[i].points.size());
		mesh.lowest = FVector3{ std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max() };
		mesh.highest = mesh.lowest * -1.0f;

		for (size_t point = 0; point < mesh.positions.size(); ++point)
		{
			const FVector3 posed = PosePoint(p_geometries[i].points[point], p_bones);
			mesh.positions[point] = posed;
			mesh.lowest = { std::min(mesh.lowest.x, posed.x), std::min(mesh.lowest.y, posed.y), std::min(mesh.lowest.z, posed.z) };
			mesh.highest = { std::max(mesh.highest.x, posed.x), std::max(mesh.highest.y, posed.y), std::max(mesh.highest.z, posed.z) };
		}
	}
}

bool OvCore::Animation::PosedSkin::IsOf(std::span<const SkinGeometry> p_geometries) const
{
	return m_meshes.size() == p_geometries.size() && (m_meshes.empty() || m_meshes.front().geometry == p_geometries.data());
}

std::vector<OvCore::Animation::SkinHit> OvCore::Animation::PosedSkin::CastRay(
	const FMatrix4& p_modelToWorld,
	const FVector3& p_origin,
	const FVector3& p_direction,
	float p_distance
) const
{
	const float length = FVector3::Length(p_direction);

	if (!std::isfinite(length) || length <= 0.0f || !std::isfinite(p_distance) || p_distance <= 0.0f)
	{
		return {};
	}

	// A share of the ray is the same in the model's space, however the model is scaled
	const FVector3 way = p_direction * (p_distance / length);
	const FMatrix4 worldToModel = FMatrix4::Inverse(p_modelToWorld);
	const FMatrix4 normalToWorld = FMatrix4::Transpose(worldToModel);
	const Double3 origin = ToDouble(ToXYZ(worldToModel * FVector4{ p_origin.x, p_origin.y, p_origin.z, 1.0f }));
	const Double3 goes = ToDouble(ToXYZ(worldToModel * FVector4{ way.x, way.y, way.z, 0.0f }));

	struct Met
	{
		double share;
		SkinHit hit;
	};

	std::vector<Met> met;

	for (const auto& mesh : m_meshes)
	{
		if (!MeetsBox(origin, goes, mesh.lowest, mesh.highest))
		{
			continue;
		}

		const auto& indices = mesh.geometry->indices;
		const auto& points = mesh.geometry->points;

		for (size_t i = 0; i + 2 < indices.size(); i += 3)
		{
			const Double3 first = ToDouble(mesh.positions[indices[i]]);
			const Double3 one = Subtract(ToDouble(mesh.positions[indices[i + 1]]), first);
			const Double3 other = Subtract(ToDouble(mesh.positions[indices[i + 2]]), first);
			const Double3 normal = Cross(one, other);
			const double facing = Dot(normal, goes);

			// A triangle that the ray goes along is not gone through, nor is one without an area
			if (facing == 0.0)
			{
				continue;
			}

			const Double3 from = Subtract(origin, first);
			const double share = -Dot(normal, from) / facing;
			const Double3 across = Cross(from, goes);
			const double second = -Dot(other, across) / facing;
			const double third = Dot(one, across) / facing;

			if (
				!(share >= 0.0 && share <= 1.0) ||
				!(second >= -kEdgeShare && third >= -kEdgeShare && second + third <= 1.0 + kEdgeShare)
			)
			{
				continue;
			}

			const FVector4 out = normalToWorld * FVector4{
				static_cast<float>(normal[0]), static_cast<float>(normal[1]), static_cast<float>(normal[2]), 0.0f
			};

			met.push_back({ share, {
				.point = p_origin + way * static_cast<float>(share),
				.normal = FVector3::Normalize(ToXYZ(out)),
				.distance = p_distance * static_cast<float>(share),
				.bone = FindBone({ &points[indices[i]], &points[indices[i + 1]], &points[indices[i + 2]] }, { 1.0 - second - third, second, third }),
				.materialIndex = mesh.geometry->materialIndex,
				.entering = facing < 0.0
			} });
		}
	}

	std::sort(met.begin(), met.end(), [](const Met& p_left, const Met& p_right) { return p_left.share < p_right.share; });

	std::vector<SkinHit> hits;
	hits.reserve(met.size());

	for (size_t i = 0; i < met.size(); ++i)
	{
		bool same = false;

		for (size_t j = i; !same && j > 0 && met[i].share - met[j - 1].share <= kSameShare; --j)
		{
			same = met[j - 1].hit.entering == met[i].hit.entering;
		}

		if (!same)
		{
			hits.push_back(met[i].hit);
		}
	}

	return hits;
}
