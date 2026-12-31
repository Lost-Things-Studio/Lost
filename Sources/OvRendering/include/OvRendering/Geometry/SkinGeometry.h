/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstdint>
#include <vector>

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
	* The triangles of a mesh of a skinned model, kept in memory beside those of the graphics card
	*/
	struct SkinGeometry
	{
		std::vector<SkinPoint> points;
		std::vector<uint32_t> indices; // Three per triangle
		uint32_t materialIndex = 0;
	};
}
