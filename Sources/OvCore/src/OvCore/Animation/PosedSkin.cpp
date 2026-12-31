/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

#include <OvCore/Animation/PosedSkin.h>
#include <OvMaths/FVector4.h>

namespace
{
	using OvMaths::FMatrix4;
	using OvMaths::FVector3;
	using OvMaths::FVector4;
	using OvRendering::Geometry::SkinGeometry;
	using OvRendering::Geometry::SkinPart;
	using OvRendering::Geometry::SkinPoint;

	using Double3 = std::array<double, 3>;

	// How far out of a triangle a ray may pass and still meet it, as a share of the triangle: one that goes through an edge
	// meets at least one of its two triangles
	constexpr double kEdgeShare = 1e-7;

	// How near each other two hits are the same one, met on the edge of two triangles, as a share of the ray
	constexpr double kSameShare = 1e-7;

	// How much larger the box of a part is than its points need, as a share
	constexpr float kBoxShare = 1e-5f;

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

	// The lowest and the highest corner of a box that holds a part in a pose. Each of its points is between where the bones that
	// carry it have it, so within the box around all of their balls
	std::pair<FVector3, FVector3> FindBox(const SkinPart& p_part, std::span<const FMatrix4> p_bones)
	{
		constexpr float kFarthest = std::numeric_limits<float>::max();
		FVector3 lowest{ kFarthest, kFarthest, kFarthest };
		FVector3 highest = lowest * -1.0f;

		for (const auto& reach : p_part.reaches)
		{
			const FMatrix4 bone = reach.bone && *reach.bone < p_bones.size() ? p_bones[*reach.bone] : FMatrix4::Identity;

			const auto place = [&](size_t p_row)
			{
				const float* row = bone.data + p_row * 4;
				return row[0] * reach.center.x + row[1] * reach.center.y + row[2] * reach.center.z + row[3];
			};

			// How far a ball goes along an axis, once a bone has scaled it, and a little more for what is lost by rounding
			const auto extend = [&](size_t p_row)
			{
				const float* row = bone.data + p_row * 4;
				return reach.radius * std::hypot(row[0], row[1], row[2]) * (1.0f + kBoxShare) + std::abs(place(p_row)) * kBoxShare;
			};

			lowest = {
				std::min(lowest.x, place(0) - extend(0)), std::min(lowest.y, place(1) - extend(1)), std::min(lowest.z, place(2) - extend(2))
			};
			highest = {
				std::max(highest.x, place(0) + extend(0)), std::max(highest.y, place(1) + extend(1)), std::max(highest.z, place(2) + extend(2))
			};
		}

		return { lowest, highest };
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
	m_bones.assign(p_bones.begin(), p_bones.end());
	m_meshes.resize(p_geometries.size());

	for (size_t i = 0; i < p_geometries.size(); ++i)
	{
		auto& mesh = m_meshes[i];
		mesh.geometry = &p_geometries[i];
		mesh.positions.resize(p_geometries[i].points.size());
		mesh.parts.resize(p_geometries[i].parts.size());
		std::ranges::transform(p_geometries[i].parts, mesh.parts.begin(), [this](const SkinPart& p_part)
		{
			const auto [lowest, highest] = FindBox(p_part, m_bones);
			return PosedPart{ .lowest = lowest, .highest = highest };
		});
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
)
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

	const auto castAt = [&](const PosedMesh& p_mesh, const std::vector<uint32_t>& p_indices)
	{
		const auto& points = p_mesh.geometry->points;

		for (size_t i = 0; i + 2 < p_indices.size(); i += 3)
		{
			const Double3 first = ToDouble(p_mesh.positions[p_indices[i]]);
			const Double3 one = Subtract(ToDouble(p_mesh.positions[p_indices[i + 1]]), first);
			const Double3 other = Subtract(ToDouble(p_mesh.positions[p_indices[i + 2]]), first);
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
				.bone = FindBone({ &points[p_indices[i]], &points[p_indices[i + 1]], &points[p_indices[i + 2]] }, { 1.0 - second - third, second, third }),
				.materialIndex = p_mesh.geometry->materialIndex,
				.entering = facing < 0.0
			} });
		}
	};

	for (auto& mesh : m_meshes)
	{
		for (size_t i = 0; i < mesh.parts.size(); ++i)
		{
			const auto& part = mesh.geometry->parts[i];
			auto& posed = mesh.parts[i];

			if (!MeetsBox(origin, goes, posed.lowest, posed.highest))
			{
				continue;
			}

			if (!posed.posed)
			{
				for (const uint32_t point : part.points)
				{
					mesh.positions[point] = PosePoint(mesh.geometry->points[point], m_bones);
				}

				posed.posed = true;
			}

			castAt(mesh, part.indices);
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
