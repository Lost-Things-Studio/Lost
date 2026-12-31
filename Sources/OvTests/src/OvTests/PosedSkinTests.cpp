/**
* @project: Overload
* @author: Overload Tech.
* @licence: MIT
*/

#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include <vector>

#include <doctest/doctest.h>

#include <OvCore/Animation/PosedSkin.h>
#include <OvMaths/FMatrix4.h>
#include <OvMaths/FQuaternion.h>

using OvCore::Animation::PosedSkin;
using OvMaths::FMatrix4;
using OvMaths::FQuaternion;
using OvMaths::FVector3;
using OvRendering::Geometry::DivideSkin;
using OvRendering::Geometry::SkinGeometry;
using OvRendering::Geometry::SkinPart;
using OvRendering::Geometry::SkinPoint;

namespace
{
	const FVector3 kDown{ 0.0f, -1.0f, 0.0f };
	const FVector3 kLeft{ -1.0f, 0.0f, 0.0f };

	// A box 1 m wide and deep and 2 m high, its feet on the ground: a bone carries its bottom, and another one its top
	SkinGeometry Box()
	{
		SkinGeometry box;
		std::vector<uint32_t> indices;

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
			indices.insert(indices.end(), { face[0], face[1], face[2], face[0], face[2], face[3] });
		}

		box.parts = DivideSkin(box.points, indices);
		return box;
	}

	// A solid with a point at 2 m on each side, at 1 m up and down, and at 0.5 m ahead and behind, that two bones carry by halves
	SkinGeometry Spindle()
	{
		SkinGeometry spindle;

		for (const auto& [x, y, z] : std::array<std::array<float, 3>, 6>{ {
			{ 2.0f, 0.0f, 0.0f }, { -2.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, 0.5f }, { 0.0f, 0.0f, -0.5f }
		} })
		{
			spindle.points.push_back({ .position = { x, y, z }, .boneIDs = { 0, 1 }, .boneWeights = { 0.5f, 0.5f } });
		}

		std::vector<uint32_t> indices;

		for (uint32_t side = 0; side < 8; ++side)
		{
			indices.insert(indices.end(), { side & 1, 2 + (side >> 1 & 1), 4 + (side >> 2) });
		}

		spindle.parts = DivideSkin(spindle.points, indices);
		return spindle;
	}

	// Triangles without order around the origin, within 1 m, that four bones carry together. None carries a few of the points,
	// nor a few whole triangles
	SkinGeometry Tangle(std::mt19937& p_random)
	{
		std::uniform_real_distribution<float> share{ 0.0f, 1.0f };
		SkinGeometry tangle;
		std::vector<uint32_t> indices;

		for (uint32_t i = 0; i < 300; ++i)
		{
			SkinPoint point{ .position = { share(p_random) * 2.0f - 1.0f, share(p_random) * 2.0f - 1.0f, share(p_random) * 2.0f - 1.0f } };
			const bool carried = i % 50 != 0 && i % 60 >= 3;
			const float first = share(p_random);
			point.boneIDs[0] = i % 4;
			point.boneIDs[1] = i / 4 % 4;
			point.boneWeights[0] = carried ? first : 0.0f;
			point.boneWeights[1] = carried ? 1.0f - first : 0.0f;
			tangle.points.push_back(point);
			indices.push_back(i);
		}

		tangle.parts = DivideSkin(tangle.points, indices);
		return tangle;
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

	TEST_CASE("a skin is divided by the bone that carries each triangle the most, and every triangle is in one part")
	{
		const SkinGeometry box = Box();
		REQUIRE(box.parts.size() == 2);

		// Of each side, one triangle has two corners at the bottom, and the other has two at the top
		for (uint32_t bone = 0; bone < 2; ++bone)
		{
			const auto& part = box.parts[bone];
			CHECK(part.indices.size() == 6 * 3);
			CHECK(part.points.size() > 4);
			REQUIRE(part.reaches.size() == 2);
			CHECK(part.reaches[bone].bone == bone);
			CHECK(part.reaches[bone].center.y == doctest::Approx(bone * 2.0f));
			CHECK(part.reaches[bone].radius == doctest::Approx(std::sqrt(0.5f)));
		}

		CHECK(DivideSkin(box.points, {}).empty());
	}

	TEST_CASE("a ray meets the same of a skin in parts as of one that is a single part, wherever its bones are")
	{
		std::mt19937 random{ 48 };
		std::uniform_real_distribution<float> share{ -1.0f, 1.0f };
		std::vector<SkinGeometry> parts{ Tangle(random) }, whole{ parts };
		size_t met = 0;

		// Its box is everywhere
		whole[0].parts = { SkinPart{ .reaches = { { .radius = 1000.0f } } } };

		for (const auto& part : parts[0].parts)
		{
			auto& all = whole[0].parts[0];
			all.indices.insert(all.indices.end(), part.indices.begin(), part.indices.end());
			all.points.insert(all.points.end(), part.points.begin(), part.points.end());
		}

		REQUIRE(parts[0].parts.size() == 5);

		for (int pose = 0; pose < 20; ++pose)
		{
			std::vector<FMatrix4> bones;

			for (int bone = 0; bone < 4; ++bone)
			{
				const FQuaternion turn = FQuaternion::Normalize({ share(random), share(random), share(random), share(random) });
				const float scale = 1.0f + share(random) * 0.5f;
				bones.push_back(
					FMatrix4::Translation({ share(random) * 3.0f, share(random) * 3.0f, share(random) * 3.0f }) *
					FQuaternion::ToMatrix4(turn) * FMatrix4::Scaling({ scale, scale, scale })
				);
			}

			PosedSkin skin, single;
			skin.Pose(parts, bones);
			single.Pose(whole, bones);

			for (int ray = 0; ray < 50; ++ray)
			{
				const FVector3 from{ share(random) * 5.0f, share(random) * 5.0f, share(random) * 5.0f };
				const FVector3 way{ share(random), share(random), share(random) };
				const auto hits = skin.CastRay(FMatrix4::Identity, from, way, 8.0f);
				const auto expected = single.CastRay(FMatrix4::Identity, from, way, 8.0f);
				met += hits.size();
				REQUIRE(hits.size() == expected.size());

				for (size_t i = 0; i < hits.size(); ++i)
				{
					CHECK(hits[i].distance == expected[i].distance);
					CHECK(hits[i].bone == expected[i].bone);
				}
			}
		}

		CHECK(met > 500);
	}

	TEST_CASE("a ray meets the very tips of a part, however far its bones have it")
	{
		const std::vector<SkinGeometry> spindle{ Spindle() };
		constexpr std::array<float, 3> kTips{ 2.0f, 1.0f, 0.5f };

		const auto expectTips = [&](std::vector<FMatrix4> p_bones, const FVector3& p_center, float p_scale)
		{
			PosedSkin skin;
			skin.Pose(spindle, p_bones);

			for (size_t axis = 0; axis < 3; ++axis)
			{
				for (const float side : { -1.0f, 1.0f })
				{
					// Across the solid, a hair from the point that it has there
					std::array<float, 3> from{}, way{};
					from[axis] = side * kTips[axis] * 0.99f;
					from[(axis + 1) % 3] = -10.0f;
					from[(axis + 2) % 3] = 0.001f;
					way[(axis + 1) % 3] = 1.0f;
					CAPTURE(axis);
					CAPTURE(side);
					CHECK(skin.CastRay(
						FMatrix4::Identity, p_center + FVector3{ from[0], from[1], from[2] } * p_scale, { way[0], way[1], way[2] }, 100.0f
					).size() == 2);
				}
			}
		};

		const FMatrix4 still = FMatrix4::Identity;
		const FMatrix4 larger = FMatrix4::Scaling({ 3.0f, 3.0f, 3.0f });
		const FMatrix4 away = FMatrix4::Translation({ 40.0f, -30.0f, 20.0f });
		expectTips({ still, still }, { 0.0f, 0.0f, 0.0f }, 1.0f);
		expectTips({ larger, larger }, { 0.0f, 0.0f, 0.0f }, 3.0f);
		expectTips({ still, away }, { 20.0f, -15.0f, 10.0f }, 1.0f);
		expectTips({ away, still }, { 20.0f, -15.0f, 10.0f }, 1.0f);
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
