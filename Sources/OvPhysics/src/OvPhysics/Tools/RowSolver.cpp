/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <limits>

#include <OvPhysics/Tools/RowSolver.h>

namespace
{
	double Dot(const std::array<double, 3>& p_left, const std::array<double, 3>& p_right)
	{
		return p_left[0] * p_right[0] + p_left[1] * p_right[1] + p_left[2] * p_right[2];
	}

	void AddScaled(std::array<double, 3>& p_target, const std::array<double, 3>& p_way, double p_scale)
	{
		p_target[0] += p_way[0] * p_scale;
		p_target[1] += p_way[1] * p_scale;
		p_target[2] += p_way[2] * p_scale;
	}
}

void OvPhysics::Tools::RowSolver::Begin(const RowBody& p_body)
{
	m_body = p_body;
	m_rows.clear();
}

bool OvPhysics::Tools::RowSolver::Add(const VelocityRow& p_row)
{
	if (p_row.pressedBy != VelocityRow::kNone)
	{
		// One below 0 becomes larger than any
		const bool known = static_cast<size_t>(p_row.pressedBy) < m_rows.size();

		if (!known || m_rows[p_row.pressedBy].asked.pressedBy != VelocityRow::kNone)
		{
			return false;
		}
	}

	Row& row = m_rows.emplace_back();
	const auto& turn = p_row.turn;

	row.asked = p_row;
	// A friction holds nothing at the least
	row.asked.share = std::max(p_row.share, 0.0);
	row.turns = {
		m_body.xx * turn[0] + m_body.xy * turn[1] + m_body.xz * turn[2],
		m_body.xy * turn[0] + m_body.yy * turn[1] + m_body.yz * turn[2],
		m_body.xz * turn[0] + m_body.yz * turn[1] + m_body.zz * turn[2]
	};

	// A row that the body does not yield to, as one that goes nowhere, pushes nothing
	const double yields = Dot(p_row.way, p_row.way) * m_body.yields + Dot(turn, row.turns);

	row.mass = yields > 0.0 ? 1.0 / yields : 0.0;
	row.softMass = yields > 0.0 ? 1.0 / (yields + p_row.softness) : 0.0;
	return true;
}

OvPhysics::Tools::RowVelocity OvPhysics::Tools::RowSolver::Solve(const RowVelocity& p_velocity, uint32_t p_rounds)
{
	return GoThrough(p_velocity, p_rounds, &VelocityRow::goal, true);
}

OvPhysics::Tools::RowVelocity OvPhysics::Tools::RowSolver::Keep(const RowVelocity& p_velocity, uint32_t p_rounds)
{
	return GoThrough(p_velocity, p_rounds, &VelocityRow::keptGoal, false);
}

OvPhysics::Tools::RowVelocity OvPhysics::Tools::RowSolver::GoThrough(RowVelocity p_velocity, uint32_t p_rounds, double VelocityRow::* p_goal, bool p_soft)
{
	for (uint32_t round = 0; round < p_rounds; ++round)
	{
		for (Row& row : m_rows)
		{
			const VelocityRow& asked = row.asked;
			const double lacks = asked.*p_goal - Dot(asked.way, p_velocity.linear) - Dot(asked.turn, p_velocity.angular);
			const double push = p_soft
				? row.push + (lacks - asked.softness * row.push) * row.softMass
				: row.push + lacks * row.mass;

			const bool rubs = asked.pressedBy != VelocityRow::kNone;
			const double most = rubs ? m_rows[asked.pressedBy].push * asked.share : std::numeric_limits<double>::infinity();
			const double held = std::clamp(push, rubs ? -most : 0.0, most);

			AddScaled(p_velocity.linear, asked.way, m_body.yields * (held - row.push));
			AddScaled(p_velocity.angular, row.turns, held - row.push);
			row.push = held;
		}
	}

	return p_velocity;
}
