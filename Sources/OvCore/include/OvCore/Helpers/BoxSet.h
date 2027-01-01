/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <OvMaths/FQuaternion.h>
#include <OvMaths/FVector3.h>

namespace OvCore::Helpers
{
	/**
	* Boxes that nothing else than a script knows of: the bags that a character wears, the crates of a cart. They are in
	* groups, each of which goes as a whole with something that moves, such as a bone. It tells how deep a limb is in them, and
	* how far a ball has to go to be out of them, for what a script moves to go around them: no physical object is made for
	* any of them, and no step of the physics is waited for
	*/
	class BoxSet
	{
	public:
		static constexpr uint32_t kMaxGroups = 1024;

		/**
		* Adds a box to a group. A group that is new is at the origin, and is not turned
		* @param p_group below kMaxGroups
		* @param p_center in the axes of the group
		* @param p_rotation
		* @param p_halfExtents
		*/
		void Add(uint32_t p_group, const OvMaths::FVector3& p_center, const OvMaths::FQuaternion& p_rotation, const OvMaths::FVector3& p_halfExtents);

		/**
		* Places a group: all of its boxes go there with it
		* @param p_group below kMaxGroups
		* @param p_position
		* @param p_rotation
		*/
		void Place(uint32_t p_group, const OvMaths::FVector3& p_position, const OvMaths::FQuaternion& p_rotation);

		/**
		* Returns how deep a capsule goes into the box that it is the deepest in, or 0 when it is in none of them
		* @param p_from where the middle of its first end is
		* @param p_to where that of its other end is
		* @param p_radius
		*/
		float GetDepth(const OvMaths::FVector3& p_from, const OvMaths::FVector3& p_to, float p_radius) const;

		/**
		* Returns how far a ball goes along a way to be out of all the boxes, 0 for one that is in none where it is. One that
		* comes out of a box into another one goes on until it is out of that one too
		* @param p_center
		* @param p_radius
		* @param p_direction a unit vector
		*/
		float GetWayOut(const OvMaths::FVector3& p_center, float p_radius, const OvMaths::FVector3& p_direction) const;

	private:
		using Point = std::array<float, 3>;

		struct Box
		{
			OvMaths::FVector3 center;
			OvMaths::FVector3 halfExtents;

			// Its axes, in those of its group
			std::array<OvMaths::FVector3, 3> axes;

			// How far its corners are from its middle
			float reach;
		};

		struct Group
		{
			OvMaths::FVector3 position = { 0.0f, 0.0f, 0.0f };
			std::array<OvMaths::FVector3, 3> axes = { OvMaths::FVector3{ 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
			std::vector<Box> boxes;
		};

		Group& GetGroup(uint32_t p_group);

		static Point ToAxes(const OvMaths::FVector3& p_vector, const std::array<OvMaths::FVector3, 3>& p_axes);
		static float GetGap(const Box& p_box, const Point& p_point);
		static float GetNearest(const Box& p_box, const Point& p_from, const Point& p_way);
		static float GetWayOutOfGroup(const Group& p_group, const OvMaths::FVector3& p_center, float p_radius, const OvMaths::FVector3& p_direction);
		static float GetWayOutOf(const Box& p_box, const Point& p_center, float p_radius, const Point& p_way);

		std::vector<Group> m_groups;
		size_t m_boxCount = 0;
	};
}
