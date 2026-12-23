/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <cmath>

#include <OvCore/Animation/TwoBoneIKSolver.h>

namespace
{
	using OvMaths::FQuaternion;
	using OvMaths::FVector3;

	constexpr float kEpsilon = 0.000001f;

	// The sine of the angle under which a hinge is taken to lie along a bone
	constexpr float kLeastHinge = 0.05f;

	bool IsFinite(const FVector3& p_value)
	{
		return std::isfinite(p_value.x) && std::isfinite(p_value.y) && std::isfinite(p_value.z);
	}

	bool IsFinite(const FQuaternion& p_value)
	{
		return std::isfinite(p_value.x) && std::isfinite(p_value.y) && std::isfinite(p_value.z) && std::isfinite(p_value.w);
	}

	FQuaternion SafeNormalize(const FQuaternion& p_value)
	{
		const float length = FQuaternion::Length(p_value);
		return length > kEpsilon ? p_value / length : FQuaternion::Identity;
	}

	// A unit vector square to the given one, the same for the same input
	FVector3 Perpendicular(const FVector3& p_direction)
	{
		const FVector3 unit = FVector3::Normalize(p_direction);
		const FVector3 other = std::abs(unit.x) < 0.9f ? FVector3{ 1.0f, 0.0f, 0.0f } : FVector3{ 0.0f, 1.0f, 0.0f };
		return FVector3::Normalize(FVector3::Cross(unit, other));
	}

	// The angle between two sides of a triangle, across from the third
	float InteriorAngle(float p_opposite, float p_side, float p_otherSide)
	{
		const float cosine = (p_side * p_side + p_otherSide * p_otherSide - p_opposite * p_opposite) / (2.0f * p_side * p_otherSide);
		return std::acos(std::clamp(cosine, -1.0f, 1.0f));
	}

	// What takes the mid from the pose to the hinge's rest, in the model's space: nothing to do without one
	FQuaternion TurnToRest(const OvCore::Animation::TwoBoneIKInput& p_input)
	{
		if (!p_input.hingeRest || FQuaternion::Length(*p_input.hingeRest) < kEpsilon)
		{
			return FQuaternion::Identity;
		}

		const FQuaternion rest = SafeNormalize(p_input.rootRotation) * SafeNormalize(*p_input.hingeRest);
		return SafeNormalize(rest * FQuaternion::Inverse(SafeNormalize(p_input.midRotation)));
	}

	// The mid's hinge in the model's space, square to the bone that turns about it, for a mid that is turned first. Nothing
	// for one that could not bend the chain: along either bone
	std::optional<FVector3> FindHinge(const OvCore::Animation::TwoBoneIKInput& p_input, const FQuaternion& p_turn, const FVector3& p_upper, const FVector3& p_lower)
	{
		if (!p_input.hingeAxis || FVector3::Length(*p_input.hingeAxis) < kEpsilon)
		{
			return std::nullopt;
		}

		const FVector3 along = FVector3::Normalize(p_lower);
		const FVector3 axis = p_turn * (SafeNormalize(p_input.midRotation) * FVector3::Normalize(*p_input.hingeAxis));
		const FVector3 square = axis - along * FVector3::Dot(axis, along);

		if (FVector3::Length(square) < kLeastHinge)
		{
			return std::nullopt;
		}

		const FVector3 hinge = FVector3::Normalize(square);
		return FVector3::Length(FVector3::Cross(hinge, FVector3::Normalize(p_upper))) < kLeastHinge ? std::nullopt : std::optional{ hinge };
	}

	// How far the lower bone turns about a hinge for the angle at the mid to be the given one: from where the chain is as
	// straight as the hinge lets it be, the way that bends it
	float HingeTurn(const FVector3& p_hinge, const FVector3& p_upper, const FVector3& p_lower, float p_interior)
	{
		const float ahead = FVector3::Dot(p_upper, p_lower);
		const float aside = FVector3::Dot(p_upper, FVector3::Cross(p_hinge, p_lower));
		const float most = std::sqrt(ahead * ahead + aside * aside);
		const float wanted = -FVector3::Length(p_upper) * FVector3::Length(p_lower) * std::cos(p_interior);

		return std::atan2(aside, ahead) + std::acos(std::clamp(wanted / most, -1.0f, 1.0f));
	}

	FQuaternion Blend(const FQuaternion& p_from, const FQuaternion& p_to, float p_weight)
	{
		if (p_weight <= 0.0f) return p_from;
		if (p_weight >= 1.0f) return p_to;
		return SafeNormalize(FQuaternion::Slerp(p_from, p_to, p_weight));
	}
}

float OvCore::Animation::TwoBoneIKSolver::SoftDistance(float p_distance, float p_length, float p_softness)
{
	if (p_softness <= 0.0f || p_length <= 0.0f)
	{
		return p_distance;
	}

	const float soft = std::min(p_softness, 1.0f) * p_length;
	const float hard = p_length - soft;

	if (p_distance <= hard)
	{
		return p_distance;
	}

	return hard + soft * (1.0f - std::exp(-(p_distance - hard) / soft));
}

OvMaths::FQuaternion OvCore::Animation::TwoBoneIKSolver::FromToRotation(const FVector3& p_from, const FVector3& p_to)
{
	const float fromLength = FVector3::Length(p_from);
	const float toLength = FVector3::Length(p_to);

	if (fromLength < kEpsilon || toLength < kEpsilon)
	{
		return FQuaternion::Identity;
	}

	const FVector3 from = p_from / fromLength;
	const FVector3 to = p_to / toLength;
	const float dot = FVector3::Dot(from, to);

	if (dot >= 1.0f - 0.0000001f)
	{
		return FQuaternion::Identity;
	}

	// Opposite directions: half a turn about any axis square to them
	if (dot <= -1.0f + 0.0000001f)
	{
		const FVector3 axis = Perpendicular(from);
		return FQuaternion{ axis.x, axis.y, axis.z, 0.0f };
	}

	const FVector3 cross = FVector3::Cross(from, to);
	const float s = std::sqrt((1.0f + dot) * 2.0f);
	return SafeNormalize(FQuaternion{ cross.x / s, cross.y / s, cross.z / s, s * 0.5f });
}

OvMaths::FQuaternion OvCore::Animation::TwoBoneIKSolver::AngleAxis(const FVector3& p_axis, float p_angle)
{
	const float half = p_angle * 0.5f;
	const float s = std::sin(half);
	return FQuaternion{ p_axis.x * s, p_axis.y * s, p_axis.z * s, std::cos(half) };
}

OvCore::Animation::TwoBoneIKResult OvCore::Animation::TwoBoneIKSolver::Solve(const TwoBoneIKInput& p_input, const TwoBoneIKSettings& p_settings)
{
	// The pose as it is, for every way out that leaves it alone
	TwoBoneIKResult result;
	result.rootRotation = p_input.rootRotation;
	result.midRotation = p_input.midRotation;
	result.tipRotation = p_input.tipRotation;
	result.midPosition = p_input.midPosition;
	result.tipPosition = p_input.tipPosition;
	result.bendAxis = p_input.fallbackAxis.value_or(FVector3{ 0.0f, 0.0f, 0.0f });

	const float weight = std::isfinite(p_settings.weight) ? std::clamp(p_settings.weight, 0.0f, 1.0f) : 0.0f;
	if (weight <= 0.0f)
	{
		result.state = ETwoBoneIKState::IDLE;
		return result;
	}

	const bool finite =
		IsFinite(p_input.rootPosition) && IsFinite(p_input.midPosition) && IsFinite(p_input.tipPosition) &&
		IsFinite(p_input.rootRotation) && IsFinite(p_input.midRotation) && IsFinite(p_input.tipRotation) &&
		IsFinite(p_input.targetPosition) &&
		(!p_input.targetRotation || IsFinite(*p_input.targetRotation)) &&
		(!p_input.hintPosition || IsFinite(*p_input.hintPosition)) &&
		(!p_input.hingeAxis || IsFinite(*p_input.hingeAxis)) &&
		(!p_input.hingeRest || IsFinite(*p_input.hingeRest)) &&
		std::isfinite(p_settings.positionWeight) && std::isfinite(p_settings.rotationWeight) &&
		std::isfinite(p_settings.hintWeight) && std::isfinite(p_settings.softness);

	if (!finite)
	{
		result.state = ETwoBoneIKState::DEGENERATE;
		return result;
	}

	const FVector3 a = p_input.rootPosition;
	const FVector3 b = p_input.midPosition;
	const FVector3 c = p_input.tipPosition;
	const FVector3 goal = FVector3::Lerp(c, p_input.targetPosition, std::clamp(p_settings.positionWeight, 0.0f, 1.0f));

	// The mid's hinge, if it has one, and where the mid turns about it from: its rest, or the pose
	const FVector3 ab = b - a;
	const FQuaternion toRest = TurnToRest(p_input);
	const auto hinge = FindHinge(p_input, toRest, ab, toRest * (c - b));
	const FQuaternion fromPose = hinge ? toRest : FQuaternion::Identity;
	const FVector3 bc = fromPose * (c - b);
	const float upper = FVector3::Length(ab);
	const float lower = FVector3::Length(bc);
	const float length = upper + lower;

	const FVector3 at = goal - a;
	const float distance = FVector3::Length(at);

	if (upper < kEpsilon || lower < kEpsilon || distance < kEpsilon * std::max(length, 1.0f))
	{
		result.reachError = FVector3::Distance(c, goal);
		result.state = ETwoBoneIKState::DEGENERATE;
		return result;
	}

	// How far the tip will be from the root: softened, then within what the two bones can make
	const float reach = SoftDistance(distance, length, std::clamp(p_settings.softness, 0.0f, 0.5f));
	const float shortest = std::abs(upper - lower) + 0.00001f * length;
	const float longest = length * (1.0f - 0.00001f);
	const float wanted = std::max(std::min(reach, longest), std::min(shortest, longest));

	// The plane to bend in: the hinge's, else the animation's, else the hint's, else the last frame's, else one square to
	// the chain
	const float bent = 0.0001f * upper * lower;
	FVector3 axis = hinge.value_or(FVector3::Cross(ab, bc));

	if (FVector3::Length(axis) < bent && p_input.hintPosition)
	{
		axis = FVector3::Cross(*p_input.hintPosition - a, bc);
	}

	if (FVector3::Length(axis) < bent && p_input.fallbackAxis && IsFinite(*p_input.fallbackAxis))
	{
		const FVector3 along = FVector3::Normalize(bc);
		axis = *p_input.fallbackAxis - along * FVector3::Dot(*p_input.fallbackAxis, along);
	}

	if (FVector3::Length(axis) < bent)
	{
		axis = FVector3::Cross(at, bc);
	}

	if (FVector3::Length(axis) < bent)
	{
		axis = Perpendicular(bc);
	}

	axis = FVector3::Normalize(axis);

	// The mid bends so that the root and the tip are as far apart as wanted
	const float before = InteriorAngle(FVector3::Length(c - a), upper, lower);
	const float after = InteriorAngle(wanted, upper, lower);
	const FQuaternion midTurn = AngleAxis(axis, hinge ? HingeTurn(axis, ab, bc, after) : before - after);

	FQuaternion midRotation = SafeNormalize(midTurn * fromPose * p_input.midRotation);
	FQuaternion tipRotation = SafeNormalize(midTurn * fromPose * p_input.tipRotation);
	const FVector3 bentTip = b + midTurn * bc;

	// The root turns the tip onto the line to the goal
	FQuaternion rootTurn = FromToRotation(bentTip - a, at);

	// Then about that line, to bring the mid towards the hint. A hinge tells which way the mid goes, however straight the
	// chain is
	if (p_input.hintPosition && p_settings.hintWeight > 0.0f)
	{
		const FVector3 line = FVector3::Normalize(at);
		const FVector3 mid = rootTurn * ab;
		const FVector3 hint = *p_input.hintPosition - a;
		const FVector3 midAcross = hinge ? FVector3::Cross(line, rootTurn * axis) * length : mid - line * FVector3::Dot(mid, line);
		const FVector3 hintAcross = hint - line * FVector3::Dot(hint, line);

		if (FVector3::Length(midAcross) > 0.03f * length && FVector3::Length(hintAcross) > kEpsilon)
		{
			const float angle = std::atan2(
				FVector3::Dot(FVector3::Cross(midAcross, hintAcross), line),
				FVector3::Dot(midAcross, hintAcross)
			);
			rootTurn = SafeNormalize(AngleAxis(line, angle * std::min(p_settings.hintWeight, 1.0f)) * rootTurn);
		}
	}

	const FQuaternion rootRotation = SafeNormalize(rootTurn * p_input.rootRotation);
	midRotation = SafeNormalize(rootTurn * midRotation);
	tipRotation = SafeNormalize(rootTurn * tipRotation);

	const FVector3 solvedMid = a + rootTurn * ab;
	const FVector3 solvedTip = a + rootTurn * (bentTip - a);

	// The tip turns towards the target's rotation
	if (p_input.targetRotation && p_settings.rotationWeight > 0.0f)
	{
		tipRotation = Blend(tipRotation, SafeNormalize(*p_input.targetRotation), std::min(p_settings.rotationWeight, 1.0f));
	}

	result.bendAxis = FVector3::Normalize(rootTurn * axis);
	result.reachError = FVector3::Distance(solvedTip, goal);
	result.state = result.reachError <= std::max(0.0001f * length, 0.00001f) ? ETwoBoneIKState::REACHED : ETwoBoneIKState::OUT_OF_REACH;

	if (weight >= 1.0f)
	{
		result.rootRotation = rootRotation;
		result.midRotation = midRotation;
		result.tipRotation = tipRotation;
		result.midPosition = solvedMid;
		result.tipPosition = solvedTip;
		return result;
	}

	// A part of the solve: each bone turns by its share over its parent, as the animation would blend them
	const FQuaternion rootBlend = Blend(p_input.rootRotation, rootRotation, weight);
	const FQuaternion midBlend = SafeNormalize(rootBlend * Blend(
		FQuaternion::Inverse(p_input.rootRotation) * p_input.midRotation,
		FQuaternion::Inverse(rootRotation) * midRotation,
		weight
	));
	const FQuaternion tipBlend = SafeNormalize(midBlend * Blend(
		FQuaternion::Inverse(p_input.midRotation) * p_input.tipRotation,
		FQuaternion::Inverse(midRotation) * tipRotation,
		weight
	));

	result.rootRotation = rootBlend;
	result.midRotation = midBlend;
	result.tipRotation = tipBlend;
	result.midPosition = a + rootBlend * (FQuaternion::Inverse(p_input.rootRotation) * ab);
	result.tipPosition = result.midPosition + midBlend * (FQuaternion::Inverse(p_input.midRotation) * bc);
	return result;
}
