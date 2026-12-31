/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <OvMaths/FMatrix4.h>
#include <OvMaths/FVector3.h>
#include <OvRendering/Geometry/SkinGeometry.h>

namespace OvCore::Animation
{
	/**
	* Where a ray goes through a skin, in the space of the ray
	*/
	struct SkinHit
	{
		OvMaths::FVector3 point;
		OvMaths::FVector3 normal;		// Out of the skin
		float distance = 0.0f;			// From the ray's origin
		std::optional<uint32_t> bone;	// The one that carries the skin the most there, none for a mesh that no bone carries
		uint32_t materialIndex = 0;
		bool entering = true;			// Whether the ray goes in there, or comes out
	};

	/**
	* The triangles of a skinned model where a pose puts them, as the vertex shader does, for rays to go through
	*/
	class PosedSkin
	{
	public:
		/**
		* Puts the skin in a pose. Its points are worked out only where a ray comes near
		* @param p_geometries The model's meshes, which have to outlive the pose
		* @param p_bones The skinning matrix of each bone. A point that none of them carries stays where it is at rest
		*/
		void Pose(std::span<const OvRendering::Geometry::SkinGeometry> p_geometries, std::span<const OvMaths::FMatrix4> p_bones);

		/**
		* Whether it is the skin of these meshes: a model that is loaded again in place has others
		* @param p_geometries
		*/
		bool IsOf(std::span<const OvRendering::Geometry::SkinGeometry> p_geometries) const;

		/**
		* Every place where a ray goes through the skin, in or out, from the nearest to the furthest
		* @param p_modelToWorld Where the model stands in the space of the ray
		* @param p_origin
		* @param p_direction Of any length
		* @param p_distance How far the ray goes
		*/
		std::vector<SkinHit> CastRay(
			const OvMaths::FMatrix4& p_modelToWorld,
			const OvMaths::FVector3& p_origin,
			const OvMaths::FVector3& p_direction,
			float p_distance
		);

	private:
		struct PosedPart
		{
			OvMaths::FVector3 lowest;	// The box that the pose has it in
			OvMaths::FVector3 highest;
			bool posed = false;			// Whether its points are where the pose puts them
		};

		struct PosedMesh
		{
			const OvRendering::Geometry::SkinGeometry* geometry = nullptr;
			std::vector<OvMaths::FVector3> positions;
			std::vector<PosedPart> parts;
		};

		std::vector<PosedMesh> m_meshes;
		std::vector<OvMaths::FMatrix4> m_bones;
	};
}
