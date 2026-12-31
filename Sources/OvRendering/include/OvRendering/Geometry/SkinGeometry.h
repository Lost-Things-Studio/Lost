/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <OvMaths/FVector3.h>
#include <OvRendering/Animation/SkeletalData.h>

namespace OvRendering::Geometry
{
	/**
	* A vertex of a skinned model as the processor needs it: its place at rest, and the bones that carry it. One of a mesh
	* that no bone carries has no weight
	*/
	struct SkinPoint
	{
		float position[3];
		uint32_t boneIDs[Animation::kMaxBonesPerVertex] = {};
		float boneWeights[Animation::kMaxBonesPerVertex] = {};
	};

	/**
	* The points of a part of a skin that a bone carries, alone or with others: a ball around them, at rest
	*/
	struct SkinReach
	{
		std::optional<uint32_t> bone; // None for those that no bone carries
		OvMaths::FVector3 center;
		float radius = 0.0f;
	};

	/**
	* The triangles of a mesh that one bone carries the most. Wherever a pose puts them, they are within the box around its
	* reaches: a ray that goes by that box needs none of their points
	*/
	struct SkinPart
	{
		std::vector<uint32_t> indices;	// Three per triangle, among the points of the mesh
		std::vector<uint32_t> points;	// Those of its triangles, once each
		std::vector<SkinReach> reaches;
	};

	/**
	* The triangles of a mesh of a skinned model, kept in memory beside those of the graphics card
	*/
	struct SkinGeometry
	{
		std::vector<SkinPoint> points;
		std::vector<SkinPart> parts;
		uint32_t materialIndex = 0;
	};

	/**
	* The parts of a mesh, by the bone that carries each triangle the most
	* @param p_points
	* @param p_indices Three per triangle
	*/
	std::vector<SkinPart> DivideSkin(const std::vector<SkinPoint>& p_points, const std::vector<uint32_t>& p_indices);
}
