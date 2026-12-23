/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <cmath>
#include <algorithm>
#include <limits>
#include <optional>
#include <numbers>

#include <doctest/doctest.h>

#include <OvCore/Animation/TwoBoneIKSolver.h>

using OvCore::Animation::ETwoBoneIKState;
using OvCore::Animation::TwoBoneIKInput;
using OvCore::Animation::TwoBoneIKResult;
using OvCore::Animation::TwoBoneIKSettings;
using OvCore::Animation::TwoBoneIKSolver;
using OvMaths::FQuaternion;
using OvMaths::FVector3;

namespace
{
	constexpr float kPi = std::numbers::pi_v<float>;

	// The angle between two rotations, radians
	float Angle(const FQuaternion& p_a, const FQuaternion& p_b)
	{
		const float dot = std::abs(FQuaternion::DotProduct(FQuaternion::Normalize(p_a), FQuaternion::Normalize(p_b)));
		return 2.0f * std::acos(std::min(dot, 1.0f));
	}

	bool SameRotation(const FQuaternion& p_a, const FQuaternion& p_b, float p_tolerance = 1e-4f)
	{
		return std::abs(std::abs(FQuaternion::DotProduct(FQuaternion::Normalize(p_a), FQuaternion::Normalize(p_b))) - 1.0f) <= p_tolerance;
	}

	bool Near(const FVector3& p_a, const FVector3& p_b, float p_tolerance)
	{
		return FVector3::Distance(p_a, p_b) <= p_tolerance;
	}

	bool Finite(const FVector3& p_value)
	{
		return std::isfinite(p_value.x) && std::isfinite(p_value.y) && std::isfinite(p_value.z);
	}

	bool Finite(const FQuaternion& p_value)
	{
		return std::isfinite(p_value.x) && std::isfinite(p_value.y) && std::isfinite(p_value.z) && std::isfinite(p_value.w);
	}

	// The angle at the mid, between the two bones: pi for a straight chain
	float MidAngle(const FVector3& p_root, const FVector3& p_mid, const FVector3& p_tip)
	{
		return FVector3::AngleBetween(p_root - p_mid, p_tip - p_mid);
	}

	// An arm hanging down from the origin, a little bent forward at the elbow, each joint turned its own way
	TwoBoneIKInput Arm()
	{
		TwoBoneIKInput input;
		input.rootPosition = { 0.0f, 0.0f, 0.0f };
		input.midPosition = { 0.0f, -0.3f, 0.05f };
		input.tipPosition = { 0.0f, -0.55f, 0.0f };
		input.rootRotation = FQuaternion(FVector3{ 10.0f, 20.0f, 30.0f });
		input.midRotation = FQuaternion(FVector3{ -40.0f, 5.0f, 15.0f });
		input.tipRotation = FQuaternion(FVector3{ 0.0f, 90.0f, -20.0f });
		input.targetPosition = { 0.2f, -0.3f, 0.25f };
		return input;
	}

	// A leg from the hip down, nearly straight, whose knee turns about X, a positive turn taking the foot back. Its shin
	// is a little off the plane the knee bends in, as a pose the physics gave it is
	TwoBoneIKInput Leg(float p_aside = 0.01f)
	{
		TwoBoneIKInput input;
		input.rootPosition = { 0.1f, 0.9f, 0.0f };
		input.midPosition = { 0.1f, 0.45f, 0.0f };
		input.tipPosition = { 0.1f + p_aside, 0.0f, -0.001f };
		input.rootRotation = FQuaternion::Identity;
		input.midRotation = FQuaternion::Identity;
		input.tipRotation = FQuaternion::Identity;
		input.targetPosition = { 0.1f, 0.2f, 0.1f };
		input.hintPosition = FVector3{ 0.1f, 0.5f, 1.0f };
		input.hingeAxis = FVector3{ 1.0f, 0.0f, 0.0f };
		return input;
	}

	// The same leg, each bone with axes of its own, whose knee is bent, then leans aside and twists as no hinge does. Its
	// rest is a straight leg
	TwoBoneIKInput LooseLeg(float p_bend, float p_lean)
	{
		TwoBoneIKInput input = Leg();
		input.rootRotation = FQuaternion(FVector3{ 10.0f, 25.0f, -5.0f });
		input.hingeRest = FQuaternion(FVector3{ 0.0f, 0.0f, 90.0f }) * FQuaternion(FVector3{ 0.0f, 40.0f, 0.0f });

		// The shin goes down the axes of the thigh as the knee is at rest
		const FVector3 shin = FQuaternion::Inverse(*input.hingeRest) * FVector3{ 0.0f, -0.45f, 0.0f };
		input.hingeAxis = FQuaternion::Inverse(*input.hingeRest) * FVector3{ 1.0f, 0.0f, 0.0f };

		const FQuaternion pose = FQuaternion(FVector3{ p_bend, 0.0f, 0.0f }) * FQuaternion(FVector3{ 0.0f, 12.0f, p_lean });
		input.midRotation = input.rootRotation * pose * *input.hingeRest;
		input.tipRotation = input.midRotation * FQuaternion(FVector3{ 20.0f, 0.0f, 0.0f });
		input.midPosition = input.rootPosition + input.rootRotation * FVector3{ 0.0f, -0.45f, 0.0f };
		input.tipPosition = input.midPosition + input.midRotation * shin;
		return input;
	}

	// How far the mid turned from its hinge's rest, in the root's axes: about X alone for the leg above
	FQuaternion OverRest(const TwoBoneIKInput& p_input, const FQuaternion& p_root, const FQuaternion& p_mid)
	{
		const FQuaternion turn = FQuaternion::Normalize(FQuaternion::Inverse(p_root) * p_mid * FQuaternion::Inverse(*p_input.hingeRest));
		return turn.w < 0.0f ? turn * -1.0f : turn;
	}

	// The joints' positions must follow the bones' rotations: each bone's offset turns as its bone turned
	void CheckRigid(const TwoBoneIKInput& p_input, const TwoBoneIKResult& p_result)
	{
		const FQuaternion rootTurn = p_result.rootRotation * FQuaternion::Inverse(p_input.rootRotation);
		const FQuaternion midTurn = p_result.midRotation * FQuaternion::Inverse(p_input.midRotation);

		CHECK(Near(p_result.midPosition, p_input.rootPosition + rootTurn * (p_input.midPosition - p_input.rootPosition), 1e-4f));
		CHECK(Near(p_result.tipPosition, p_result.midPosition + midTurn * (p_input.tipPosition - p_input.midPosition), 1e-4f));
	}
}

TEST_SUITE("Two-bone IK")
{
	TEST_CASE("SoftDistance is the distance up to the soft part, then slows down short of the length")
	{
		CHECK(TwoBoneIKSolver::SoftDistance(0.7f, 1.0f, 0.0f) == doctest::Approx(0.7f));
		CHECK(TwoBoneIKSolver::SoftDistance(2.0f, 1.0f, 0.0f) == doctest::Approx(2.0f));
		CHECK(TwoBoneIKSolver::SoftDistance(0.75f, 1.0f, 0.2f) == doctest::Approx(0.75f));
		CHECK(TwoBoneIKSolver::SoftDistance(0.85f, 1.0f, 0.2f) == doctest::Approx(0.8f + 0.2f * (1.0f - std::exp(-0.25f))));
		CHECK(TwoBoneIKSolver::SoftDistance(0.8f, 1.0f, 0.2f) == doctest::Approx(0.8f));

		// Continuous where it starts, rising all the way, and never at the full length
		float previous = 0.0f;
		for (int i = 0; i <= 300; ++i)
		{
			const float distance = static_cast<float>(i) / 100.0f;
			const float soft = TwoBoneIKSolver::SoftDistance(distance, 1.0f, 0.2f);
			CHECK(soft >= previous - 1e-6f);
			CHECK(soft <= std::min(distance, 1.0f) + 1e-6f);
			previous = soft;
		}

		CHECK(TwoBoneIKSolver::SoftDistance(0.8001f, 1.0f, 0.2f) == doctest::Approx(0.8001f).epsilon(1e-4));
		CHECK(TwoBoneIKSolver::SoftDistance(1.0f, 1.0f, 0.2f) < 1.0f);
		CHECK(TwoBoneIKSolver::SoftDistance(1.0f, 1.0f, 0.2f) > 0.9f);
	}

	TEST_CASE("FromToRotation turns one direction onto another, opposite ones included")
	{
		const FVector3 from = FVector3::Normalize({ 1.0f, 2.0f, -0.5f });
		const FVector3 to = FVector3::Normalize({ -0.3f, 0.1f, 1.0f });
		CHECK(Near(TwoBoneIKSolver::FromToRotation(from, to) * from, to, 1e-5f));
		CHECK(Near(TwoBoneIKSolver::FromToRotation(from * 3.0f, to * 0.2f) * from, to, 1e-5f));
		CHECK(SameRotation(TwoBoneIKSolver::FromToRotation(from, from), FQuaternion::Identity));
		CHECK(Near(TwoBoneIKSolver::FromToRotation(from, -from) * from, -from, 1e-5f));
		CHECK(Near(TwoBoneIKSolver::FromToRotation({ 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }) * FVector3{ 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, 1e-5f));
		CHECK(SameRotation(TwoBoneIKSolver::FromToRotation({ 0.0f, 0.0f, 0.0f }, to), FQuaternion::Identity));
	}

	TEST_CASE("a target within reach gets the tip, and the bones keep their lengths")
	{
		const TwoBoneIKInput input = Arm();
		const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});

		CHECK(result.state == ETwoBoneIKState::REACHED);
		CHECK(result.reachError < 1e-4f);
		CHECK(Near(result.tipPosition, input.targetPosition, 1e-4f));
		CHECK(FVector3::Distance(result.midPosition, input.rootPosition) == doctest::Approx(FVector3::Distance(input.midPosition, input.rootPosition)).epsilon(1e-4));
		CHECK(FVector3::Distance(result.tipPosition, result.midPosition) == doctest::Approx(FVector3::Distance(input.tipPosition, input.midPosition)).epsilon(1e-4));
		CheckRigid(input, result);

		// Without a rotation to go to, the tip keeps its turn over the mid
		CHECK(SameRotation(FQuaternion::Inverse(result.midRotation) * result.tipRotation, FQuaternion::Inverse(input.midRotation) * input.tipRotation));
	}

	TEST_CASE("the chain bends in the plane the animation gives it")
	{
		const TwoBoneIKInput input = Arm();
		const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});

		// The arm bends about X: its elbow stays in front of the line from the shoulder to the wrist
		const FVector3 axis = FVector3::Normalize(FVector3::Cross(input.midPosition - input.rootPosition, input.tipPosition - input.midPosition));
		const FVector3 solvedAxis = FVector3::Normalize(FVector3::Cross(result.midPosition - input.rootPosition, result.tipPosition - result.midPosition));
		CHECK(FVector3::Dot(result.bendAxis, solvedAxis) > 0.999f);
		CHECK(std::abs(FVector3::Dot(axis, { 1.0f, 0.0f, 0.0f })) > 0.999f);
	}

	TEST_CASE("a target out of reach leaves the chain straight towards it")
	{
		TwoBoneIKInput input = Arm();
		input.targetPosition = { 0.0f, -2.0f, 1.0f };
		const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});

		const float length = FVector3::Distance(input.midPosition, input.rootPosition) + FVector3::Distance(input.tipPosition, input.midPosition);
		const FVector3 direction = FVector3::Normalize(input.targetPosition - input.rootPosition);

		CHECK(result.state == ETwoBoneIKState::OUT_OF_REACH);
		CHECK(Near(result.tipPosition, input.rootPosition + direction * length, 1e-3f));
		CHECK(result.reachError == doctest::Approx(FVector3::Length(input.targetPosition - input.rootPosition) - length).epsilon(1e-3));
		CHECK(MidAngle(input.rootPosition, result.midPosition, result.tipPosition) > kPi - 0.02f);
		CheckRigid(input, result);
	}

	TEST_CASE("the softness stops the chain short of straight, smoothly")
	{
		TwoBoneIKInput input = Arm();
		const float length = FVector3::Distance(input.midPosition, input.rootPosition) + FVector3::Distance(input.tipPosition, input.midPosition);
		input.targetPosition = FVector3{ 0.0f, -1.0f, 0.0f } * length;

		TwoBoneIKSettings settings;
		settings.softness = 0.1f;
		const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, settings);

		CHECK(result.state == ETwoBoneIKState::OUT_OF_REACH);
		CHECK(FVector3::Length(result.tipPosition - input.rootPosition) == doctest::Approx(TwoBoneIKSolver::SoftDistance(length, length, 0.1f)).epsilon(1e-3));
		CHECK(MidAngle(input.rootPosition, result.midPosition, result.tipPosition) < kPi - 0.1f);

		// Well within reach, the softness changes nothing
		input.targetPosition = { 0.1f, -0.3f, 0.1f };
		CHECK(TwoBoneIKSolver::Solve(input, settings).state == ETwoBoneIKState::REACHED);

		// The tip's distance never jumps as the target goes out along a line
		std::optional<float> previous;
		for (int i = 0; i <= 100; ++i)
		{
			input.targetPosition = FVector3{ 0.0f, -1.0f, 0.2f } * (0.3f + 0.01f * static_cast<float>(i));
			const float reach = FVector3::Length(TwoBoneIKSolver::Solve(input, settings).tipPosition - input.rootPosition);
			if (previous)
			{
				CHECK(reach >= *previous - 1e-4f);
				CHECK(reach - *previous < 0.02f);
			}
			previous = reach;
		}
	}

	TEST_CASE("the mid bends towards its hint, on either side")
	{
		TwoBoneIKInput input = Arm();
		input.targetPosition = { 0.0f, -0.35f, 0.2f };

		input.hintPosition = FVector3{ -1.0f, -0.2f, 0.0f };
		const TwoBoneIKResult left = TwoBoneIKSolver::Solve(input, {});
		input.hintPosition = FVector3{ 1.0f, -0.2f, 0.0f };
		const TwoBoneIKResult right = TwoBoneIKSolver::Solve(input, {});

		CHECK(left.state == ETwoBoneIKState::REACHED);
		CHECK(right.state == ETwoBoneIKState::REACHED);
		CHECK(left.midPosition.x < -0.05f);
		CHECK(right.midPosition.x > 0.05f);
		CHECK(Near(left.tipPosition, input.targetPosition, 1e-4f));
		CHECK(Near(right.tipPosition, input.targetPosition, 1e-4f));
		CheckRigid(input, left);
		CheckRigid(input, right);

		// Half the hint's weight turns the chain half way
		TwoBoneIKSettings half;
		half.hintWeight = 0.5f;
		input.hintPosition = FVector3{ -1.0f, -0.2f, 0.0f };
		const TwoBoneIKResult partly = TwoBoneIKSolver::Solve(input, half);
		CHECK(partly.midPosition.x > left.midPosition.x);
		CHECK(Near(partly.tipPosition, input.targetPosition, 1e-4f));
	}

	TEST_CASE("a straight chain bends without a NaN, towards its hint, else about its fallback axis")
	{
		TwoBoneIKInput input = Arm();
		input.midPosition = { 0.0f, -0.3f, 0.0f };
		input.tipPosition = { 0.0f, -0.6f, 0.0f };
		input.targetPosition = { 0.0f, -0.4f, 0.0f };

		const TwoBoneIKResult plain = TwoBoneIKSolver::Solve(input, {});
		CHECK(plain.state == ETwoBoneIKState::REACHED);
		CHECK(Finite(plain.midPosition));
		CHECK(Finite(plain.rootRotation));
		CHECK(Near(plain.tipPosition, input.targetPosition, 1e-4f));
		CHECK(FVector3::Distance(plain.midPosition, FVector3{ 0.0f, -0.2f, 0.0f }) > 0.05f);

		// The same input gives the same answer
		const TwoBoneIKResult again = TwoBoneIKSolver::Solve(input, {});
		CHECK(Near(again.midPosition, plain.midPosition, 1e-6f));

		input.hintPosition = FVector3{ 0.0f, -0.3f, 1.0f };
		const TwoBoneIKResult hinted = TwoBoneIKSolver::Solve(input, {});
		CHECK(hinted.midPosition.z > 0.1f);
		CHECK(Near(hinted.tipPosition, input.targetPosition, 1e-4f));

		input.hintPosition.reset();
		input.fallbackAxis = FVector3{ 0.0f, 0.0f, 1.0f };
		const TwoBoneIKResult fallback = TwoBoneIKSolver::Solve(input, {});
		CHECK(std::abs(fallback.midPosition.z) < 1e-4f);
		CHECK(std::abs(fallback.midPosition.x) > 0.1f);
		CHECK(std::abs(FVector3::Dot(fallback.bendAxis, { 0.0f, 0.0f, 1.0f })) > 0.999f);
	}

	TEST_CASE("a mid with a hinge turns about it alone, whatever the plane of the pose")
	{
		for (const float aside : { -0.05f, -0.01f, 0.0f, 0.01f, 0.05f })
		{
			CAPTURE(aside);
			const TwoBoneIKInput input = Leg(aside);
			const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});

			CHECK(result.state == ETwoBoneIKState::REACHED);
			CHECK(Near(result.tipPosition, input.targetPosition, 1e-4f));
			CheckRigid(input, result);

			// The knee goes ahead, and all it did is to turn about its own X, the way that takes the foot back
			const FQuaternion knee = FQuaternion::Normalize(FQuaternion::Inverse(result.rootRotation) * result.midRotation);
			const FVector3 hinge = FVector3::Normalize({ knee.x, knee.y, knee.z }) * (knee.w < 0.0f ? -1.0f : 1.0f);
			CHECK(result.midPosition.z > 0.1f);
			CHECK(hinge.x > 0.99f);

			// The thigh does not twist: its own X still points aside
			CHECK((result.rootRotation * FVector3{ 1.0f, 0.0f, 0.0f }).x > 0.98f);
		}

		// A hinge that is not quite square to the shin counts for the part of it that is: the foot still gets there
		TwoBoneIKInput slanted = Leg(0.01f);
		slanted.hingeAxis = FVector3{ 1.0f, 0.4f, 0.0f };
		CHECK(Near(TwoBoneIKSolver::Solve(slanted, {}).tipPosition, slanted.targetPosition, 1e-4f));

		// Without the hinge, a shin that is off by a hair takes the thigh round with it
		TwoBoneIKInput plain = Leg(0.01f);
		plain.hingeAxis.reset();
		CHECK((TwoBoneIKSolver::Solve(plain, {}).rootRotation * FVector3{ 1.0f, 0.0f, 0.0f }).x < 0.5f);
	}

	TEST_CASE("a hinge bends one way, from a pose bent the other way too")
	{
		TwoBoneIKInput input = Leg(0.0f);
		input.tipPosition = { 0.1f, 0.05f, 0.2f };
		input.hintPosition.reset();
		const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});

		CHECK(result.state == ETwoBoneIKState::REACHED);
		CHECK(Near(result.tipPosition, input.targetPosition, 1e-4f));
		CHECK(FVector3::Cross(result.midPosition - input.rootPosition, result.tipPosition - result.midPosition).x > 0.01f);

		// A hinge the other way round bends it the other way
		input.hingeAxis = FVector3{ -1.0f, 0.0f, 0.0f };
		const TwoBoneIKResult back = TwoBoneIKSolver::Solve(input, {});
		CHECK(back.state == ETwoBoneIKState::REACHED);
		CHECK(FVector3::Cross(back.midPosition - input.rootPosition, back.tipPosition - back.midPosition).x < -0.01f);
	}

	TEST_CASE("the hint turns the hinge, on either side, and a chain that straightens keeps its turn")
	{
		TwoBoneIKInput input = Leg();
		for (const float side : { -1.0f, 1.0f })
		{
			CAPTURE(side);
			input.targetPosition = { 0.1f, 0.2f, 0.0f };
			input.hintPosition = FVector3{ 0.1f + side, 0.5f, 0.0f };
			const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});
			CHECK((result.midPosition.x - 0.1f) * side > 0.1f);
			CHECK(std::abs(result.midPosition.z) < 0.01f);
		}

		// Out to its full length and past it: the thigh never turns by more than the step asks
		input.hintPosition = FVector3{ 0.6f, 0.5f, 0.5f };
		std::optional<FQuaternion> previous;
		for (int i = 0; i <= 200; ++i)
		{
			input.targetPosition = { 0.1f, 0.2f - 0.002f * static_cast<float>(i), 0.0f };
			const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});
			CHECK(FVector3::Dot(result.bendAxis, FVector3::Normalize({ 1.0f, 0.0f, -1.0f })) > 0.99f);
			if (previous)
			{
				CHECK(Angle(*previous, result.rootRotation) < 0.1f);
			}
			previous = result.rootRotation;
		}
	}

	TEST_CASE("a hinge that could not bend the chain is left out")
	{
		TwoBoneIKInput plain = Leg();
		plain.hingeAxis.reset();
		const TwoBoneIKResult without = TwoBoneIKSolver::Solve(plain, {});

		// None, one along the shin, and one along the thigh of a bent leg
		for (const FVector3& hinge : { FVector3{ 0.0f, 0.0f, 0.0f }, FVector3{ 0.0f, 1.0f, 0.0f } })
		{
			TwoBoneIKInput input = Leg();
			input.hingeAxis = hinge;
			const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});
			CHECK(result.state == ETwoBoneIKState::REACHED);
			CHECK(SameRotation(result.rootRotation, without.rootRotation));
			CHECK(SameRotation(result.midRotation, without.midRotation));
		}

		TwoBoneIKInput bent = Leg();
		bent.tipPosition = { 0.1f, 0.45f, -0.45f };
		bent.hingeAxis = FVector3{ 0.0f, 1.0f, 0.0f };
		CHECK(TwoBoneIKSolver::Solve(bent, {}).state == ETwoBoneIKState::REACHED);

		TwoBoneIKInput broken = Leg();
		broken.hingeAxis = FVector3{ std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f };
		CHECK(TwoBoneIKSolver::Solve(broken, {}).state == ETwoBoneIKState::DEGENERATE);
	}

	TEST_CASE("a hinge with a rest takes the lean and the twist of the pose out of the mid")
	{
		for (const float bend : { -30.0f, 0.0f, 50.0f })
		{
			for (const float lean : { -15.0f, 0.0f, 15.0f })
			{
				CAPTURE(bend);
				CAPTURE(lean);
				const TwoBoneIKInput input = LooseLeg(bend, lean);
				const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});

				CHECK(result.state == ETwoBoneIKState::REACHED);
				CHECK(Near(result.tipPosition, input.targetPosition, 1e-4f));
				CheckRigid(input, result);

				// From its rest, the knee did nothing but turn about its hinge, the way that bends it
				const FQuaternion turn = OverRest(input, result.rootRotation, result.midRotation);
				CHECK(std::abs(turn.y) < 1e-4f);
				CHECK(std::abs(turn.z) < 1e-4f);
				CHECK(turn.x > 0.1f);

				// The foot keeps its own turn over the shin
				CHECK(SameRotation(FQuaternion::Inverse(result.midRotation) * result.tipRotation,
					FQuaternion::Inverse(input.midRotation) * input.tipRotation));
			}
		}

		// Without the rest, the lean stays
		TwoBoneIKInput loose = LooseLeg(0.0f, 15.0f);
		loose.hingeRest.reset();
		const TwoBoneIKResult result = TwoBoneIKSolver::Solve(loose, {});
		const FQuaternion left = OverRest(LooseLeg(0.0f, 15.0f), result.rootRotation, result.midRotation);
		CHECK(std::hypot(left.y, left.z) > 0.1f);

		// At half the weight, half the way from the pose
		const TwoBoneIKInput input = LooseLeg(0.0f, 15.0f);
		const TwoBoneIKResult whole = TwoBoneIKSolver::Solve(input, {});
		const TwoBoneIKResult half = TwoBoneIKSolver::Solve(input, { .weight = 0.5f });
		const FQuaternion posed = OverRest(input, input.rootRotation, input.midRotation);
		const FQuaternion solved = OverRest(input, whole.rootRotation, whole.midRotation);
		CHECK(SameRotation(OverRest(input, half.rootRotation, half.midRotation), FQuaternion::Slerp(posed, solved, 0.5f)));
	}

	TEST_CASE("the rest of a hinge counts for nothing without one that bends the chain")
	{
		const auto same = [](const TwoBoneIKInput& p_first, const TwoBoneIKInput& p_second)
		{
			const TwoBoneIKResult first = TwoBoneIKSolver::Solve(p_first, {});
			const TwoBoneIKResult second = TwoBoneIKSolver::Solve(p_second, {});
			return SameRotation(first.rootRotation, second.rootRotation, 1e-6f) && SameRotation(first.midRotation, second.midRotation, 1e-6f);
		};

		TwoBoneIKInput plain = LooseLeg(30.0f, 15.0f);
		plain.hingeAxis.reset();
		plain.hingeRest.reset();

		// No hinge, or one along the shin
		TwoBoneIKInput alone = LooseLeg(30.0f, 15.0f);
		alone.hingeAxis.reset();
		CHECK(same(alone, plain));
		alone.hingeAxis = FQuaternion::Inverse(*alone.hingeRest) * FVector3{ 0.0f, 1.0f, 0.0f };
		CHECK(same(alone, plain));

		// A rest of no length is none
		TwoBoneIKInput hinged = LooseLeg(30.0f, 15.0f);
		hinged.hingeRest.reset();
		TwoBoneIKInput empty = hinged;
		empty.hingeRest = FQuaternion{ 0.0f, 0.0f, 0.0f, 0.0f };
		CHECK(same(empty, hinged));
		CHECK_FALSE(same(LooseLeg(30.0f, 15.0f), hinged));

		empty.hingeRest = FQuaternion{ std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, 1.0f };
		CHECK(TwoBoneIKSolver::Solve(empty, {}).state == ETwoBoneIKState::DEGENERATE);
	}

	TEST_CASE("the tip turns to the target's rotation by the rotation weight")
	{
		TwoBoneIKInput input = Arm();
		input.targetRotation = FQuaternion(FVector3{ 30.0f, -60.0f, 10.0f });

		const TwoBoneIKResult full = TwoBoneIKSolver::Solve(input, {});
		CHECK(SameRotation(full.tipRotation, *input.targetRotation));

		TwoBoneIKSettings none;
		none.rotationWeight = 0.0f;
		const TwoBoneIKResult kept = TwoBoneIKSolver::Solve(input, none);
		CHECK(SameRotation(FQuaternion::Inverse(kept.midRotation) * kept.tipRotation, FQuaternion::Inverse(input.midRotation) * input.tipRotation));

		TwoBoneIKSettings half;
		half.rotationWeight = 0.5f;
		const TwoBoneIKResult partly = TwoBoneIKSolver::Solve(input, half);
		const float fromKept = Angle(partly.tipRotation, kept.tipRotation);
		const float toTarget = Angle(partly.tipRotation, *input.targetRotation);
		CHECK(fromKept == doctest::Approx(toTarget).epsilon(0.02));
	}

	TEST_CASE("the weights blend the solve over the animation")
	{
		const TwoBoneIKInput input = Arm();

		TwoBoneIKSettings none;
		none.weight = 0.0f;
		const TwoBoneIKResult idle = TwoBoneIKSolver::Solve(input, none);
		CHECK(idle.state == ETwoBoneIKState::IDLE);
		CHECK(SameRotation(idle.rootRotation, input.rootRotation));
		CHECK(SameRotation(idle.midRotation, input.midRotation));
		CHECK(Near(idle.tipPosition, input.tipPosition, 1e-6f));

		const TwoBoneIKResult full = TwoBoneIKSolver::Solve(input, {});

		TwoBoneIKSettings half;
		half.weight = 0.5f;
		const TwoBoneIKResult partly = TwoBoneIKSolver::Solve(input, half);
		CHECK(Angle(partly.rootRotation, input.rootRotation) == doctest::Approx(Angle(partly.rootRotation, full.rootRotation)).epsilon(0.02));
		CHECK(FVector3::Distance(partly.tipPosition, input.targetPosition) > 0.01f);
		CHECK(FVector3::Distance(partly.tipPosition, input.tipPosition) > 0.01f);
		CHECK(partly.reachError < 1e-4f);
		CheckRigid(input, partly);

		// The position weight sends the tip part of the way from where it was
		TwoBoneIKSettings halfway;
		halfway.positionWeight = 0.5f;
		const TwoBoneIKResult between = TwoBoneIKSolver::Solve(input, halfway);
		CHECK(Near(between.tipPosition, FVector3::Lerp(input.tipPosition, input.targetPosition, 0.5f), 1e-4f));
	}

	TEST_CASE("what cannot be solved leaves the pose alone")
	{
		SUBCASE("a target on the root")
		{
			TwoBoneIKInput input = Arm();
			input.targetPosition = input.rootPosition;
			const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});
			CHECK(result.state == ETwoBoneIKState::DEGENERATE);
			CHECK(SameRotation(result.rootRotation, input.rootRotation));
			CHECK(Near(result.tipPosition, input.tipPosition, 1e-6f));
		}

		SUBCASE("a bone of no length")
		{
			TwoBoneIKInput input = Arm();
			input.midPosition = input.rootPosition;
			CHECK(TwoBoneIKSolver::Solve(input, {}).state == ETwoBoneIKState::DEGENERATE);
		}

		SUBCASE("a number that is not finite")
		{
			TwoBoneIKInput input = Arm();
			input.targetPosition.x = std::numeric_limits<float>::quiet_NaN();
			const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});
			CHECK(result.state == ETwoBoneIKState::DEGENERATE);
			CHECK(Finite(result.rootRotation));
			CHECK(Finite(result.tipPosition));

			TwoBoneIKSettings settings;
			settings.softness = std::numeric_limits<float>::infinity();
			CHECK(TwoBoneIKSolver::Solve(Arm(), settings).state == ETwoBoneIKState::DEGENERATE);
		}

		SUBCASE("a target nearer than the bones can fold")
		{
			TwoBoneIKInput input = Arm();
			input.tipPosition = { 0.0f, -0.4f, 0.05f };
			input.targetPosition = { 0.0f, -0.01f, 0.0f };
			const TwoBoneIKResult result = TwoBoneIKSolver::Solve(input, {});
			CHECK(result.state == ETwoBoneIKState::OUT_OF_REACH);
			CHECK(Finite(result.midPosition));
			CHECK(Finite(result.tipPosition));
		}
	}
}
