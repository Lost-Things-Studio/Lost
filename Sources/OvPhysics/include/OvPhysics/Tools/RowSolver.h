/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace OvPhysics::Tools
{
	/**
	* How a body yields to a push of one newton second: how much faster it goes, and how much faster it turns about the axes
	* of the world for one about each of them. That is a matrix, which is the same across its diagonal
	*/
	struct RowBody
	{
		double yields = 0.0;
		double xx = 0.0;
		double xy = 0.0;
		double xz = 0.0;
		double yy = 0.0;
		double yz = 0.0;
		double zz = 0.0;
	};

	/**
	* How a body goes, in meters a second, and turns, in radians a second about each axis of the world
	*/
	struct RowVelocity
	{
		std::array<double, 3> linear{};
		std::array<double, 3> angular{};
	};

	/**
	* What holds a body at a point, along a way: it has to go that way, and turn about that axis, at a speed at the least.
	* The row pushes it no more than that takes, and never pulls it
	*/
	struct VelocityRow
	{
		static constexpr int32_t kNone = -1;

		std::array<double, 3> way{};

		// How a push along the way turns the body: the arm of the point, from the middle of its mass, across the way
		std::array<double, 3> turn{};

		// The speed it has in this step, then the one that it keeps after it: see RowSolver::Solve
		double goal = 0.0;
		double keptGoal = 0.0;

		// How much slower than its goal the body may go for each newton second that the row pushes, as on something soft
		double softness = 0.0;

		// A row before this one, for a friction: this one then has the body go at just its goal, either way, and pushes no more
		// than a share of what that one does, 0 at the least
		int32_t pressedBy = kNone;
		double share = 0.0;
	};

	/**
	* Solves the velocity of a body that is moved by its own code rather than by the engine: a lamp on its chain, a bag on its
	* strap. The rows are gone through one after the other, several times, until they agree
	*/
	class RowSolver
	{
	public:
		/**
		* Begins with no row, for a body
		* @param p_body
		*/
		void Begin(const RowBody& p_body);

		/**
		* Adds a row. Returns false, and adds nothing, when it is pressed by one that is not before it, or that is a friction too
		* @param p_row
		*/
		bool Add(const VelocityRow& p_row);

		/**
		* Returns the velocity that the body has in this step, held by the rows, from the one that it would have without them
		* @param p_velocity
		* @param p_rounds how many times the rows are gone through
		*/
		RowVelocity Solve(const RowVelocity& p_velocity, uint32_t p_rounds);

		/**
		* Returns the velocity that the body keeps after the step, from the one that Solve gave it. A body that is in something
		* comes out of it faster than it should go on: a row has one goal for the step and one for what is left of it
		* @param p_velocity
		* @param p_rounds
		*/
		RowVelocity Keep(const RowVelocity& p_velocity, uint32_t p_rounds);

	private:
		struct Row
		{
			VelocityRow asked;

			// How much faster the body turns for a push of one along the row
			std::array<double, 3> turns{};

			// The push that one meter a second less takes, for a row that is hard, then for it as soft as it is
			double mass = 0.0;
			double softMass = 0.0;
			double push = 0.0;
		};

		RowVelocity GoThrough(RowVelocity p_velocity, uint32_t p_rounds, double VelocityRow::* p_goal, bool p_soft);

		RowBody m_body;
		std::vector<Row> m_rows;
	};
}
