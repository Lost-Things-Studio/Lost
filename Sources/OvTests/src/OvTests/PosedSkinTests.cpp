/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <array>
#include <vector>

#include <doctest/doctest.h>

#include <OvCore/Animation/PosedSkin.h>
#include <OvMaths/FMatrix4.h>
#include <OvMaths/FQuaternion.h>

using OvCore::Animation::PosedSkin;
using OvMaths::FMatrix4;
using OvMaths::FQuaternion;
using OvMaths::FVector3;
using OvRendering::Geometry::SkinGeometry;
using OvRendering::Geometry::SkinPoint;

namespace
{
	const FVector3 kDown{ 0.0f, -1.0f, 0.0f };
	const FVector3 kLeft{ -1.0f, 0.0f, 0.0f };

	// A box 1 m wide and deep and 2 m high, its feet on the ground: a bone carries its bottom, and another one its top
	SkinGeometry Box()
	{
		SkinGeometry box;

		for (int corner = 0; corner < 8; ++corner)
		{
			SkinPoint point{ .position = { corner & 1 ? 0.5f : -0.5f, corner & 2 ? 2.0f : 0.0f, corner & 4 ? 0.5f : -0.5f } };
			point.boneIDs[0] = corner & 2 ? 1 : 0;
			point.boneWeights[0] = 1.0f;
			box.points.push_back(point);
		}

		constexpr std::array<std::array<uint32_t, 4>, 6> kFaces{ {
			{ 0, 2, 3, 1 }, { 4, 5, 7, 6 }, { 0, 1, 5, 4 }, { 2, 6, 7, 3 }, { 0, 4, 6, 2 }, { 1, 3, 7, 5 }
		} };

		for (const auto& face : kFaces)
		{
			box.indices.insert(box.indices.end(), { face[0], face[1], face[2], face[0], face[2], face[3] });
		}

		return box;
	}
}

TEST_SUITE("Posed skin")
{
	TEST_CASE("a ray goes in and out of a skin at rest, and tells the bone that carries each side")
	{
		std::vector<SkinGeometry> box{ Box() };
		box[0].materialIndex = 3;

		PosedSkin skin;
		skin.Pose(box, {});

		const auto hits = skin.CastRay(FMatrix4::Identity, { 0.1f, 5.0f, 0.2f }, kDown * 10.0f, 20.0f);
		REQUIRE(hits.size() == 2);
		CHECK(hits[0].entering);
		CHECK(hits[0].distance == doctest::Approx(3.0f));
		CHECK(hits[0].point.y == doctest::Approx(2.0f));
		CHECK(hits[0].normal.y == doctest::Approx(1.0f));
		CHECK(hits[0].bone == 1u);
		CHECK(hits[0].materialIndex == 3);
		CHECK_FALSE(hits[1].entering);
		CHECK(hits[1].distance == doctest::Approx(5.0f));
		CHECK(hits[1].normal.y == doctest::Approx(-1.0f));
		CHECK(hits[1].bone == 0u);
	}

	TEST_CASE("the bone of a hit is the one that carries the skin the most there")
	{
		std::vector<SkinGeometry> box{ Box() };
		PosedSkin skin;
		skin.Pose(box, {});

		const auto low = skin.CastRay(FMatrix4::Identity, { 5.0f, 0.5f, 0.0f }, kLeft, 10.0f);
		const auto high = skin.CastRay(FMatrix4::Identity, { 5.0f, 1.5f, 0.0f }, kLeft, 10.0f);
		REQUIRE(low.size() == 2);
		REQUIRE(high.size() == 2);
		CHECK(low[0].bone == 0u);
		CHECK(low[1].bone == 0u);
		CHECK(high[0].bone == 1u);
		CHECK(high[1].bone == 1u);
	}

	TEST_CASE("the skin is met where its bones put it, half way for a point that two of them share")
	{
		std::vector<SkinGeometry> box{ Box() };

		for (auto& point : box[0].points)
		{
			if (point.boneIDs[0] == 1)
			{
				point.boneIDs[1] = 0;
				point.boneWeights[0] = point.boneWeights[1] = 0.5f;
			}
		}

		const std::vector<FMatrix4> bones{ FMatrix4::Identity, FMatrix4::Translation({ 0.0f, 2.0f, 0.0f }) };
		PosedSkin skin;
		skin.Pose(box, bones);

		const auto hits = skin.CastRay(FMatrix4::Identity, { 0.1f, 5.0f, 0.2f }, kDown, 10.0f);
		REQUIRE(hits.size() == 2);
		CHECK(hits[0].point.y == doctest::Approx(3.0f));
		CHECK(hits[1].point.y == doctest::Approx(0.0f));
	}

	TEST_CASE("the model stands, turned, scaled or mirrored, where its actor does")
	{
		std::vector<SkinGeometry> box{ Box() };
		PosedSkin skin;
		skin.Pose(box, {});

		const FMatrix4 stands = FMatrix4::Translation({ 10.0f, 0.0f, 0.0f }) *
			FMatrix4::Rotation(FQuaternion({ 0.0f, 0.0f, 90.0f })) * FMatrix4::Scaling({ 1.0f, 2.0f, -3.0f });

		// 4 m long now, it lies along X from 6 to 10
		const auto hits = skin.CastRay(stands, { 20.0f, 0.1f, 0.2f }, kLeft, 50.0f);
		REQUIRE(hits.size() == 2);
		CHECK(hits[0].point.x == doctest::Approx(10.0f));
		CHECK(hits[0].normal.x == doctest::Approx(1.0f));
		CHECK(hits[0].entering);
		CHECK(hits[0].bone == 0u);
		CHECK(hits[1].point.x == doctest::Approx(6.0f));
		CHECK(hits[1].distance == doctest::Approx(14.0f));
		CHECK_FALSE(hits[1].entering);
	}

	TEST_CASE("a ray through an edge or a corner of the triangles is told once a side")
	{
		std::vector<SkinGeometry> box{ Box() };
		PosedSkin skin;
		skin.Pose(box, {});

		// Along the diagonal that parts the top and the bottom in two
		for (int step = 0; step < 100; ++step)
		{
			const float at = -0.49f + 0.0098f * static_cast<float>(step);
			CHECK(skin.CastRay(FMatrix4::Identity, { at, 5.0f, at }, kDown, 10.0f).size() == 2);
			CHECK(skin.CastRay(FMatrix4::Identity, { at, 5.0f, -at }, kDown, 10.0f).size() == 2);
		}
	}

	TEST_CASE("a skin knows the meshes it is of, for those of a model that is loaded again to be posed in their turn")
	{
		std::vector<SkinGeometry> box{ Box() }, again{ Box() };
		PosedSkin skin;
		CHECK_FALSE(skin.IsOf(box));

		skin.Pose(box, {});
		CHECK(skin.IsOf(box));
		CHECK_FALSE(skin.IsOf(again));
		CHECK_FALSE(skin.IsOf({}));
	}

	TEST_CASE("a ray that starts inside meets the way out, and one too short, or without a way, meets nothing")
	{
		std::vector<SkinGeometry> box{ Box() };
		PosedSkin skin;
		skin.Pose(box, {});

		const auto out = skin.CastRay(FMatrix4::Identity, { 0.1f, 1.0f, 0.2f }, kDown, 10.0f);
		REQUIRE(out.size() == 1);
		CHECK_FALSE(out[0].entering);
		CHECK(skin.CastRay(FMatrix4::Identity, { 0.1f, 5.0f, 0.2f }, kDown, 2.9f).empty());
		CHECK(skin.CastRay(FMatrix4::Identity, { 0.1f, 5.0f, 0.2f }, { 0.0f, 0.0f, 0.0f }, 10.0f).empty());
		CHECK(skin.CastRay(FMatrix4::Identity, { 0.1f, 5.0f, 0.2f }, kDown, 0.0f).empty());
		CHECK(PosedSkin{}.CastRay(FMatrix4::Identity, { 0.1f, 5.0f, 0.2f }, kDown, 10.0f).empty());
	}
}
