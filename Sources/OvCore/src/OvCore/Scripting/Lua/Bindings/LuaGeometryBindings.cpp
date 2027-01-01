/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <OvMaths/FQuaternion.h>
#include <OvMaths/FVector3.h>

#include "OvCore/Helpers/BoxSet.h"
#include "OvCore/Helpers/DistanceField.h"

#include <sol/sol.hpp>

namespace
{
	using OvCore::Helpers::BoxSet;
	using OvCore::Helpers::DistanceField;
	using OvCore::Helpers::MeshData;

	// true, or false and why: the ground is only set when every argument is valid
	std::tuple<bool, std::optional<std::string>> SetGround(
		DistanceField& p_field,
		const sol::object& p_count,
		float p_spacing,
		float p_originX,
		float p_originZ,
		const sol::object& p_heights,
		float p_cover,
		float p_sink
	)
	{
		const auto count = p_count.as<sol::optional<double>>();
		if (!count || *count != std::floor(*count) || *count < 2.0 || *count > 4096.0)
		{
			return { false, "the sample count must be a whole number from 2 to 4096" };
		}

		if (p_heights.get_type() != sol::type::table)
		{
			return { false, "the heights must be an array of numbers" };
		}

		const auto sampleCount = static_cast<uint32_t>(*count);
		const sol::table table = p_heights.as<sol::table>();
		const size_t expected = static_cast<size_t>(sampleCount) * sampleCount;

		if (table.size() != expected)
		{
			return { false, std::format("{} heights given for {} samples", table.size(), expected) };
		}

		std::vector<float> heights(expected);

		for (size_t index = 0; index < expected; ++index)
		{
			const auto height = table.raw_get<sol::optional<double>>(index + 1);
			if (!height || !std::isfinite(*height))
			{
				return { false, std::format("the height {} is not a finite number", index + 1) };
			}

			heights[index] = static_cast<float>(*height);
		}

		if (!p_field.SetGround(sampleCount, p_spacing, p_originX, p_originZ, std::move(heights), p_cover, p_sink))
		{
			return { false, "the spacing must be positive" };
		}

		return { true, std::nullopt };
	}

	// The mesh data and the samples (x, y, z, nx, ny, nz each), or nil and nil when no surface crosses the block
	std::tuple<sol::object, sol::object> Mesh(
		sol::this_state p_state,
		const DistanceField& p_field,
		int32_t p_x,
		int32_t p_y,
		int32_t p_z,
		uint32_t p_cells,
		float p_voxel,
		sol::optional<float> p_sampleSpacing
	)
	{
		std::vector<DistanceField::Sample> samples;
		const bool sampled = p_sampleSpacing.has_value() && *p_sampleSpacing > 0.0f;
		auto mesh = p_field.Mesh(p_x, p_y, p_z, p_cells, p_voxel, sampled ? &samples : nullptr, sampled ? *p_sampleSpacing : 0.0f);

		if (!mesh)
		{
			return { sol::make_object(p_state, sol::lua_nil), sol::make_object(p_state, sol::lua_nil) };
		}

		sol::state_view lua(p_state);
		sol::table points = lua.create_table(static_cast<int>(samples.size() * 6), 0);

		int index = 1;
		for (const auto& sample : samples)
		{
			points.raw_set(index, sample.position.x, index + 1, sample.position.y, index + 2, sample.position.z,
				index + 3, sample.normal.x, index + 4, sample.normal.y, index + 5, sample.normal.z);
			index += 6;
		}

		return { sol::make_object(p_state, std::make_shared<MeshData>(std::move(*mesh))), sol::make_object(p_state, points) };
	}

	// An array of mesh data, false where no surface crosses a block, in the order of the blocks ({ x, y, z } each, whole
	// numbers); or nil and why
	std::tuple<sol::object, sol::object> MeshBlocks(
		sol::this_state p_state,
		const DistanceField& p_field,
		const sol::object& p_blocks,
		uint32_t p_cells,
		float p_voxel
	)
	{
		const auto fail = [p_state](std::string p_why) {
			return std::tuple<sol::object, sol::object>{ sol::make_object(p_state, sol::lua_nil), sol::make_object(p_state, std::move(p_why)) };
		};

		if (p_blocks.get_type() != sol::type::table)
		{
			return fail("the blocks must be an array of { x, y, z }");
		}

		const sol::table table = p_blocks.as<sol::table>();
		std::vector<std::array<int32_t, 3>> blocks;
		blocks.reserve(table.size());

		for (size_t index = 1; index <= table.size(); ++index)
		{
			const auto block = table.raw_get<sol::optional<sol::table>>(index);

			if (!block)
			{
				return fail(std::format("the block {} is not a table", index));
			}

			std::array<int32_t, 3> corner{};
			const char* axes[3] = { "x", "y", "z" };

			for (size_t axis = 0; axis < 3; ++axis)
			{
				const auto value = block->raw_get<sol::optional<double>>(axes[axis]);

				if (!value || *value != std::floor(*value) || std::abs(*value) > 1.0e9)
				{
					return fail(std::format("the block {} has no whole number {}", index, axes[axis]));
				}

				corner[axis] = static_cast<int32_t>(*value);
			}

			blocks.push_back(corner);
		}

		auto meshes = p_field.MeshBlocks(blocks, p_cells, p_voxel);
		sol::state_view lua(p_state);
		sol::table result = lua.create_table(static_cast<int>(meshes.size()), 0);

		for (size_t index = 0; index < meshes.size(); ++index)
		{
			if (meshes[index])
			{
				result.raw_set(index + 1, std::make_shared<MeshData>(std::move(*meshes[index])));
			}
			else
			{
				result.raw_set(index + 1, false);
			}
		}

		return { sol::make_object(p_state, result), sol::make_object(p_state, sol::lua_nil) };
	}

	// The group of a box set that a script tells: they are numbered from 1
	uint32_t ReadBoxGroup(const char* p_function, double p_group)
	{
		if (p_group != std::floor(p_group) || p_group < 1.0 || p_group > static_cast<double>(BoxSet::kMaxGroups))
		{
			throw sol::error(std::format("BoxSet:{}: a group is a whole number from 1 to {}", p_function, BoxSet::kMaxGroups));
		}

		return static_cast<uint32_t>(p_group) - 1;
	}
}

void BindLuaGeometry(sol::state& p_luaState)
{
	using OvMaths::FQuaternion;
	using OvMaths::FVector3;

	p_luaState.new_usertype<MeshData>("MeshData",
		sol::no_constructor,
		"GetVertexCount", [](const MeshData& p_mesh) { return p_mesh.vertices.size(); },
		"GetTriangleCount", [](const MeshData& p_mesh) { return p_mesh.indices.size() / 3; }
	);

	p_luaState.new_usertype<BoxSet>("BoxSet",
		sol::constructors<BoxSet()>(),
		"Add", [](BoxSet& p_set, const FVector3& p_center, const FVector3& p_halfExtents, sol::optional<FQuaternion> p_rotation, sol::optional<double> p_group) {
			p_set.Add(ReadBoxGroup("Add", p_group.value_or(1.0)), p_center, p_rotation.value_or(FQuaternion::Identity), p_halfExtents);
		},
		"Place", [](BoxSet& p_set, double p_group, const FVector3& p_position, const FQuaternion& p_rotation) {
			p_set.Place(ReadBoxGroup("Place", p_group), p_position, p_rotation);
		},
		"GetDepth", &BoxSet::GetDepth,
		"GetWayOut", [](const BoxSet& p_set, const FVector3& p_center, float p_radius, const FVector3& p_direction) {
			const float length = FVector3::Length(p_direction);

			if (!(length > 0.0f))
			{
				throw sol::error("BoxSet:GetWayOut: the direction has no length");
			}

			return p_set.GetWayOut(p_center, p_radius, p_direction / length);
		}
	);

	p_luaState.new_usertype<DistanceField>("DistanceField",
		sol::constructors<DistanceField()>(),
		"SetSeed", [](DistanceField& p_field, double p_seed) { p_field.SetSeed(static_cast<uint32_t>(static_cast<int64_t>(p_seed))); },
		"SetNoise", [](DistanceField& p_field, float p_amplitude, float p_frequency, sol::optional<uint32_t> p_octaves, sol::optional<float> p_floorShare) {
			p_field.SetNoise(p_amplitude, p_frequency, p_octaves.value_or(2), p_floorShare.value_or(0.2f));
		},
		"SetBlend", &DistanceField::SetBlend,
		"SetRelief", &DistanceField::SetRelief,
		"AddTube", [](DistanceField& p_field, const FVector3& p_from, const FVector3& p_to, float p_fromRadius, float p_toRadius, sol::optional<float> p_floor, sol::optional<float> p_squash) {
			p_field.AddTube(p_from, p_to, p_fromRadius, p_toRadius, p_floor.value_or(1.0f), p_squash.value_or(1.0f));
		},
		"AddEllipsoid", [](DistanceField& p_field, const FVector3& p_centre, const FVector3& p_radii, sol::optional<float> p_floor) {
			p_field.AddEllipsoid(p_centre, p_radii, p_floor.value_or(1.0f));
		},
		"AddPillar", &DistanceField::AddPillar,
		"AddBox", [](DistanceField& p_field, const FVector3& p_min, const FVector3& p_max, sol::optional<float> p_rise, sol::optional<uint32_t> p_axis) {
			p_field.AddBox(p_min, p_max, p_rise.value_or(0.0f), p_axis.value_or(0));
		},
		"SetGround", &SetGround,
		"AddOpening", &DistanceField::AddOpening,
		"AddLight", &DistanceField::AddLight,
		"GetValue", &DistanceField::GetValue,
		"FindFloor", [](const DistanceField& p_field, const FVector3& p_point, float p_depth) -> sol::optional<float> {
			const auto floor = p_field.FindFloor(p_point, p_depth);
			return floor ? sol::optional<float>(*floor) : sol::nullopt;
		},
		"GetGroundHeight", [](const DistanceField& p_field, float p_x, float p_z) -> sol::optional<float> {
			const auto height = p_field.GetGroundHeight(p_x, p_z);
			return height ? sol::optional<float>(*height) : sol::nullopt;
		},
		"Mesh", &Mesh,
		"MeshBlocks", &MeshBlocks
	);
}
